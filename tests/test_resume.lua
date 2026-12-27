-- Run from the checkout with LuaJIT. No files outside the checkout are accessed.
local target = "/mnt/onboard/Books/Example.epub"
local scenarios = {
    {"deleted", nil, 2, true},
    {"parent replaced by a file", nil, 20, true},
    {"book replaced by a directory", "directory", nil, true},
    {"unchanged", "file"},
    {"permission denied", nil, 13},
    {"read error", nil, 5},
    {"unknown error", nil, nil},
    {"root inaccessible", nil, 2, false, target, "last", true},
    {"other storage", nil, 2, false, "/mnt/other/Book.epub"},
    {"traversal", nil, 2, false, "/mnt/onboard/../other/Book.epub"},
    {"history startup", nil, 2, false, target, "history"},
    {"no previous book", nil, 2, false, false},
}
for _, case in ipairs(scenarios) do
    local name, mode, errno, remove, path, start, unavailable = unpack(case)
    if path == nil then path = target elseif not path then path = nil end
    local values = {lastfile=path, start_with=start or "last", home_dir="/mnt/onboard/Books"}
    local deletes = 0
    G_reader_settings = {
        readSetting=function(_, key) return values[key] end,
        delSetting=function(_, key)
            assert(key == "lastfile", name)
            deletes = deletes + 1
            values[key] = nil
        end,
    }
    package.loaded["libs/libkoreader-lfs"] = {attributes=function(file, attr)
        assert(attr == "mode")
        if file == "/mnt/onboard" then
            if unavailable then return nil, "unavailable", 5 end
            return "directory"
        end
        assert(file == target, name)
        return mode, "test", errno
    end}
    dofile("guest/resume.lua")
    dofile("guest/resume.lua")
    assert(deletes == (remove and 1 or 0), name)
    if remove then assert(values.lastfile == nil, name) else assert(values.lastfile == path, name) end
end
print(#scenarios, "resume cases passed")
