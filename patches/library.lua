-- ZenOS 4.4.2 on this image starts a new process after every USB share.
-- The FAT root can remount with unchanged timestamps and directory size
-- even when its filenames changed. Discard only that saved listing once.
if os.getenv("VC_PROFILE") ~= "zen" then return end
local id = io.open("/etc/build-id", "r")
if not id then return end
local version = id:read("*l")
id:close()
if version ~= "@BUILD@" then return end

local name = "modules/filebrowser/patches/browser_item_table_cache"
local function forget_root()
    local fc = require("ui/widget/filechooser")
    if type(fc._zen_invalidate_item_table_path) == "function" then
        fc:_zen_invalidate_item_table_path("/mnt/onboard")
    end
end
local function wrap(apply)
    if type(apply) ~= "function" then return apply end
    local first = true
    return function(...)
        local result = apply(...)
        if first then
            first = false
            local ok = pcall(forget_root)
            if not ok then print("VC107 library refresh unavailable") end
        end
        return result
    end
end
if package.loaded[name] then
    package.loaded[name] = wrap(package.loaded[name])
    pcall(forget_root)
else
    local loader = package.preload[name] or loadfile("/opt/zen/zenos.koplugin/" .. name .. ".lua")
    if loader then package.preload[name] = function(...) return wrap(loader(...)) end end
end
