-- Runs from the immutable system. No dependence on writable user patches.
local UI = require("ui/uimanager")
local Device = require("device")
local Event = require("ui/event")
local ButtonDialog = require("ui/widget/buttondialog")
local fd = assert(tonumber(os.getenv("VC_NOTIFY")))
local function notify(byte)
    local f = assert(io.open("/proc/self/fd/" .. fd, "w"))
    assert(f:write(byte))
    assert(f:close())
end

-- Keep KOReader's save / close / screensaver / exit sequence. Replace only
-- its deferred shell commands, which cannot distinguish the two 88 exits.
local stockNext = false
function Device:powerOff()
    self.wakeup_mgr:unsetWakeupAlarm()
    notify(stockNext and "B" or "P")
end
function Device:reboot()
    notify("P")
end

local function systemMenu()
    if Device.screen_saver_mode or UI._entered_poweroff_stage then return end
    local dialog
    local function button(label, action)
        return {text=label, callback=function()
            UI:close(dialog)
            print("VC MENU " .. label)
            if action then UI:nextTick(action) end
        end}
    end
    dialog = ButtonDialog:new{
        title = "System",
        buttons = {
            {button("Restart KOReader", function() UI:broadcastEvent(Event:new("Restart")) end)},
            {button("Share books over USB", function() UI:broadcastEvent(Event:new("RequestUSBMS")) end)},
            {button("Power off", UI.poweroff_action),
             button("Power off to Kobo", function()
                 stockNext = true
                 UI:poweroff_action()
             end)},
            {button("Cancel")},
        },
    }
    UI:show(dialog)
    print("VC SYSTEM MENU")
end

local function installMenu()
    local h = UI.event_handlers
    local press, release = assert(h.PowerPress), assert(h.PowerRelease)
    local down, held, asleep
    local function show()
        held = true
        systemMenu()
    end
    h.PowerPress = function()
        if down then return end
        down, held, asleep = true, false, Device.screen_saver_mode
        if asleep then return press() end
        UI:scheduleIn(2, show)
    end
    h.PowerRelease = function()
        UI:unschedule(show)
        down = false
        if not held then return release() end
    end
end

local onReady
local function ready()
    local plugins = require("pluginloader")
    if not plugins.loaded_plugins then
        UI:scheduleIn(.25, ready)
        return
    end
    local zen = plugins:getPluginInstance("zenos") ~= nil
    if (os.getenv("VC_PROFILE") == "zen") ~= zen then
        print("VC PROFILE FAILED")
        return UI:quit(1)
    end
    installMenu()
    notify("R")
    if require("apps/reader/readerui").instance then UI:setDirty(nil,"full") end
    if onReady then onReady() end
end
UI:scheduleIn(2, ready)
return function(callback) onReady = callback end
