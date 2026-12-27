-- Runs after the shared volume is mounted, before KOReader chooses a startup view.
-- A retry dialog here prevents Zen from initializing and signalling readiness.
local settings = G_reader_settings
if settings:readSetting("start_with") ~= "last" then return end
local file = settings:readSetting("lastfile")
if type(file) ~= "string" or not file:match("^/mnt/onboard/.+")
        or file:find("/../", 1, true) or file:sub(-3) == "/.." then return end

local lfs = require("libs/libkoreader-lfs")
local mode, _, errno = lfs.attributes(file, "mode")
-- ENOENT / ENOTDIR mean the path has gone away. Keep retry behavior for
-- inaccessible storage, I/O errors, and other uncertain failures.
if mode ~= "directory" and not (mode == nil and (errno == 2 or errno == 20)) then return end
if lfs.attributes("/mnt/onboard", "mode") ~= "directory" then return end

-- Leave reading history, annotations, home and the user's startup choice alone.
-- With no resume target, KOReader opens the library using its standard path.
settings:delSetting("lastfile")
