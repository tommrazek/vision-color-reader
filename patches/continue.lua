-- Only on Finished, let the already selected Continue tab activate the
-- first visible book. Keep Zen's hit testing, holds and other tabs intact.
if os.getenv("VC_PROFILE") ~= "zen" then return end
local id = io.open("/etc/build-id", "r")
if not id then return end
local version = id:read("*l")
id:close()
if version ~= "@BUILD@" then return end

local name = "modules/reader/end_book"
local function adapt(page)
    local prepare = page.prepareFocusTarget
    if type(prepare) ~= "function" then return page end
    function page:prepareFocusTarget(target, widget)
        local frame = prepare(self, target, widget)
        if self.preview or not target.key then return frame end
        if target.key:match("^book:") then
            frame.vc109_open = target.activate
        elseif target.key == "strip-control:continue" and self.source == "continue" then
            local page_view, tap = self, widget.onTapStripControl
            if type(tap) ~= "function" then return frame end
            function widget:onTapStripControl(arg, gesture)
                local handled = tap(self, arg, gesture)
                if not handled or page_view.closed or page_view.source ~= "continue" then return handled end
                for _, row in ipairs(page_view.layout) do
                    for _, item in ipairs(row) do
                        if item.vc109_open then return item.vc109_open() end
                    end
                end
                return handled
            end
        end
        return frame
    end
    return page
end
if package.loaded[name] then
    adapt(package.loaded[name])
else
    local loader = package.preload[name] or assert(loadfile("/opt/zen/zenos.koplugin/" .. name .. ".lua"))
    package.preload[name] = function(...) return adapt(loader(...)) end
end
