-- Adjust light restoration and display the active warmth controller.
-- Only the Auto switch changes schedule preferences.
if os.getenv("VC_PROFILE") ~= "zen" then return end
local id = io.open("/etc/build-id", "r")
if not id then return end
local version = id:read("*l")
id:close()
if version ~= "@BUILD@" then return end

local Device = require("device")
local UI = require("ui/uimanager")
local BB = require("ffi/blitbuffer")
local light = Device:getPowerDevice()
if not (light and Device:hasNaturalLightMixer() and light.fl_warmth_max == 10) then return end
local vc = {}

-- Consult the controllers which are actually loaded. A dormant schedule,
-- or one which controls only night mode, must not block manual adjustment.
local function controllers()
    local loader = package.loaded.pluginloader
    local auto = loader and loader.loaded_plugins and loader.loaded_plugins.autowarmth
    local manager = package.loaded["config/manager"]
    local cfg = manager and manager.get()
    local zen = rawget(_G, "__ZEN_UI_WARMTH_SCHEDULE")
    if not (zen and zen.initialized and cfg and cfg.features and cfg.warmth_schedule) then zen = nil end
    local via_zen = zen and (cfg.features.warmth_schedule or cfg.warmth_schedule.use_mode_values)
    local via_ko = auto and auto.activate > 0 and auto.control_warmth
    return via_ko or via_zen or false, auto, zen, cfg, via_ko, via_zen
end

function vc.automatic()
    local active = controllers()
    return active
end

local function switchWarmth()
    local on, auto, zen, cfg, via_ko, via_zen = controllers()
    local s = G_reader_settings
    local manual = light:frontlightWarmth()
    local previous = s:readSetting("vc105_warmth_source")
    -- Retain an active Zen schedule or its day/night mode binding. Don't
    -- enable a second controller or revive a dormant daytime light cutoff.
    local use_zen = zen and (via_zen or (not on and (not auto or
        (auto.activate == 0 and (auto.fl_off_during_day or previous == "zen" or previous == "mode")))))
    if use_zen then
        local timed, bound = cfg.features.warmth_schedule, cfg.warmth_schedule.use_mode_values
        cfg.features.warmth_schedule = not on and previous ~= "mode"
        cfg.warmth_schedule.use_mode_values = not on and previous == "mode"
        if not require("config/manager").save(cfg) then
            cfg.features.warmth_schedule, cfg.warmth_schedule.use_mode_values = timed, bound
            return on
        end
        if on then s:saveSetting("vc105_warmth_source", timed and "zen" or "mode") end
        zen.force_reschedule()
    end
    if via_ko or (not on and auto and not use_zen) then
        -- Keep a running night-mode or daytime light schedule independent.
        -- A fresh activation uses KOReader's fixed schedule for warmth only.
        if via_ko then
            s:saveSetting("vc105_warmth_source", auto.activate)
            if auto.control_nightmode or auto.fl_off_during_day then
                auto.control_warmth = false
            else
                auto.activate = 0
            end
        else
            if auto.activate == 0 then
                auto.activate = type(previous) == "number" and previous >= 1 and previous <= 4 and previous or 2
                auto.control_nightmode = false
                s:makeFalse("autowarmth_control_nightmode")
            end
            auto.control_warmth = true
        end
        s:saveSetting("autowarmth_activate", auto.activate)
        s:saveSetting("autowarmth_control_warmth", auto.control_warmth)
        UI:unschedule(auto.scheduleNextWarmthChange)
        auto:scheduleMidnightUpdate()
    end
    local active = controllers()
    if not on and active then
        s:saveSetting("vc105_manual_warmth", manual)
    elseif on and not active then
        local saved = s:readSetting("vc105_manual_warmth")
        if type(saved) == "number" and saved >= 0 and saved <= 100 then light:setWarmth(saved, true) end
    end
    return active
end

-- Use Zen's own switch, foreground and accent. The entire label is tappable.
function vc.control(menu, opts, available, update)
    local Frame = require("ui/widget/container/framecontainer")
    local Group = require("ui/widget/horizontalgroup")
    local Span = require("ui/widget/horizontalspan")
    local Text = require("ui/widget/textwidget")
    local Toggle = require("common/ui/zen_toggle")
    local screen = Device.screen
    local on, auto, zen = controllers()
    if not (auto or zen) then return Span:new{width=0} end
    local switch = Toggle:new{ value = on, width = screen:scaleBySize(48), height = screen:scaleBySize(24) }
    local gap = screen:scaleBySize(8)
    local label = Text:new{ text = "Auto warmth", face = opts.medium_font }
    if label:getSize().w + switch:getSize().w + gap * 4 > available then label:setText("Auto") end
    local hit = Frame:new{
        padding = 0, bordersize = 0, margin = 0,
        Group:new{ align = "center", label, Span:new{width = gap}, switch, Span:new{width = gap * 3} },
    }
    table.insert(opts.refs.toggles, {toggle = hit, callback = function()
        local active = switchWarmth()
        switch:setValue(active)
        update(active)
        UI:setDirty(menu.show_parent or menu, "ui", menu.dimen)
    end})
    return hit
end

-- Keep only a weak reference to the current panel. Changes come directly
-- from KOReader's setWarmth, including the two ZenOS schedule callbacks.
local panel = setmetatable({}, { __mode = "v" })
function vc.watch(menu, refs, sync)
    refs.vc_sync = sync
    panel.current = menu
end
local function syncPanel()
    local menu = panel.current
    local refs = menu and menu._zen_panel_refs
    if not (refs and refs.vc_sync and UI:isWidgetShown(menu.show_parent or menu)) then return end
    if UI:getTopmostVisibleWidget() == (menu.show_parent or menu) then refs.vc_sync() end
end

-- Dim and lock the slider and its two step buttons together. Selecting
-- Brightness on the shared slider restores Zen's normal accent and input.
function vc.lock(slider, minus, plus, locked)
    if locked then
        slider._accent_fill, slider._accent_track, slider._accent_knob = false, false, false
        slider.fill_color, slider.track_color, slider.knob_color =
            BB.COLOR_DARK_GRAY, BB.COLOR_DARK_GRAY, BB.COLOR_DARK_GRAY
        slider.applyPosition = function() end
    else
        slider._accent_fill, slider._accent_track, slider._accent_knob = true, true, true
        slider._night_mode = not Device.screen.night_mode
        slider.applyPosition = nil
    end
    minus:enableDisable(not locked)
    plus:enableDisable(not locked)
end

-- Stage all edits against this image's immutable Lua modules before
-- registering any of them. Preserve @filename for Zen's icon resolution.
local modules = {}
local function prepare(name, changes)
    assert(not package.loaded[name] and not package.preload[name], "Module already loaded: "..name)
    local file = "/opt/zen/zenos.koplugin/" .. name .. ".lua"
    local f = assert(io.open(file, "r"))
    local src = f:read("*a")
    f:close()
    for _, edit in ipairs(changes) do
        local pattern = edit[1]:gsub("(%W)", "%%%1")
        local count
        src, count = src:gsub(pattern, function() return edit[2] end)
        assert(count == (edit[3] or 1), "Unexpected module: "..name)
    end
    local chunk = assert(loadstring("local vc = ...\n" .. src, "@" .. file))
    modules[name] = function() return chunk(vc) end
end

-- Only the menu row gets the number. The library and reading page keep
-- their current layout and no new periodic status updates are registered.
prepare("modules/filebrowser/patches/status_bar", {
    {"local function getBatteryInfo()", "local function getBatteryInfo(menu)"},
    {'return BD.wrap(batt_symbol), batt_lvl .. "%", color',
     'return BD.wrap(batt_symbol), menu and (batt_lvl .. "%") or nil, color'},
    {"local function _buildGroup(order, face, bold_override)",
     "local function _buildGroup(order, face, bold_override, menu)"},
    {"local bold      = bold_override ~= nil and bold_override or config.bold_text or false",
     "local bold = bold_override\n        if bold == nil then bold = config.bold_text or false end"},
    {"icon, label, color, icon_image, force_color = fn()",
     "icon, label, color, icon_image, force_color = fn(menu)"},
    {"or {}, face, opts.bold_text)", "or {}, face, opts.bold_text, true)", 3},
})

-- In this Zen version the step buttons already preserve the resume flag,
-- but taps, drags and the optional light toggle omit that final step.
prepare("modules/menu/patches/quick_settings", {
    {'font_name = "x_smallinfofont",', 'font_name = "ffont", bold_text = false,'},
    {"powerd:setIntensity(target)\n                    end\n                end\n                touch_menu:updateItems(1)",
     "powerd:setIntensity(target)\n                    end\n                end\n                powerd:updateResumeFrontlightState()\n                touch_menu:updateItems(1)"},
})
prepare("modules/menu/patches/brightness_slider", {
    {"powerd:setIntensity(value)", "powerd:setIntensity(value)\n                powerd:updateResumeFrontlightState()"},
    {"local labels = { brightness =", "local auto = nl and vc.automatic()\n    local labels = { brightness ="},
    {"local function setSelected(value)", [[local function setSelected(value)
        if auto and mode == "warmth" then return end]]},
    {"local row = HorizontalGroup:new{", [[if nl then
        vc.watch(touch_menu, refs, function()
            if mode ~= "warmth" then return end
            local value = powerd:toNativeWarmth(powerd:frontlightWarmth())
            if value == nl.cur or progress._dragging then return end
            nl.cur = value
            progress:setValue(value)
            paint_value(value)
        end)
        if auto and mode == "warmth" then vc.lock(progress, minus, plus, true) end
    end
    local row = HorizontalGroup:new{]]},
    {"mode = next_mode", [[mode = next_mode
            if auto then vc.lock(progress, minus, plus, mode == "warmth") end]]},
    {"local label_row", [[local label_row
    local function onSwitch(active)
        auto = active
        if mode == "warmth" then
            vc.lock(progress, minus, plus, active)
            nl.cur = powerd:toNativeWarmth(powerd:frontlightWarmth())
            progress:setValue(nl.cur)
            number:setText(tostring(nl.cur))
        end
    end]]},
    {"label_row = HorizontalGroup:new{", [[local space = opts.inner_width - label_width - switch:getSize().w
        local control = vc.control(touch_menu, opts, space, onSwitch)
        label_row = HorizontalGroup:new{]]},
    {"math.max(0, opts.inner_width - label_width - switch:getSize().w) },",
     "math.max(0, space - control:getSize().w) }, control,"},
    {"label_row = CenterContainer:new{", [[if nl then
            local control = vc.control(touch_menu, opts, opts.inner_width - label_width, onSwitch)
            label = HorizontalGroup:new{align = "center", label, HorizontalSpan:new{width=opts.slider_gap*4}, control}
        end
        label_row = CenterContainer:new{]]},
})
-- Also support the user's choice of separate sliders.
prepare("modules/menu/patches/warmth_slider", {
    {'local nl_prefix_text = _("Warmth") .. ": "',
     'local auto = vc.automatic()\n    local nl_prefix_text = _("Warmth") .. ": "'},
    {"if warmth == nl.cur then return end", "if auto or warmth == nl.cur then return end"},
    {"local nl_cap_row = CenterContainer:new{", [[local control = vc.control(touch_menu, opts, inner_width - nl_label_group:getSize().w, function(active)
        auto = active
        vc.lock(nl_progress, nl_minus, nl_plus, active)
        nl.cur = powerd:toNativeWarmth(powerd:frontlightWarmth())
        nl_progress:setValue(nl.cur)
        nl_drag_num:setText(tostring(nl.cur))
    end)
    nl_label_group = HorizontalGroup:new{align = "center", nl_label_group, HorizontalSpan:new{width=slider_gap*4}, control}
    local nl_cap_row = CenterContainer:new{]]},
    {"refs.nl_progress = nl_progress", [[if auto then vc.lock(nl_progress, nl_minus, nl_plus, true) end
    vc.watch(touch_menu, refs, function()
        local value = powerd:toNativeWarmth(powerd:frontlightWarmth())
        if value == nl.cur or nl_progress._dragging then return end
        nl.cur = value
        nl_progress:setValue(value)
        paint_value()
    end)
    refs.nl_progress = nl_progress]]},
})
for name, loader in pairs(modules) do package.preload[name] = loader end

local setWarmth = light.setWarmth
function light:setWarmth(value, force)
    local changed = setWarmth(self, value, force)
    if changed and panel.current then UI:nextTick(syncPanel) end
    return changed
end

-- On this mixer the intensity and warmth are independent. KOReader skips
-- the initial mixer write when the lamp starts off. Apply the saved value
-- in that case, and the current value (possibly scheduled) on wake.
local function applyMixer(p)
    p:setWarmthHW(p:toNativeWarmth(p:frontlightWarmth()))
end
if light:isFrontlightOff() then applyMixer(light) end
local resume = light._resumeFrontlight
function light:_resumeFrontlight()
    applyMixer(self)
    return resume(self)
end
