-- Neutral handoff. This runs before the user volume goes offline.
local display = require("device").screen
local bb = display.bb
local colors = require("ffi/blitbuffer")
local fonts = require("ui/font")
local Text = require("ui/widget/textwidget")
local width, height = display:getWidth(), display:getHeight()
local foreground, background = colors.COLOR_WHITE, colors.COLOR_BLACK
if display.night_mode then foreground, background = background, foreground end
bb:fill(background)
local function center(message, fraction, size, weight)
    local label = Text:new{
        text = message, face = fonts:getFace("cfont", size), bold = weight,
        max_width = math.floor(width * 0.94), fgcolor = foreground,
    }
    local dims = label:getSize()
    label:paintTo(bb, math.floor((width - dims.w)/2), math.floor(height*fraction - dims.h/2))
    label:free()
end
center("USB transfer", 0.45, 34, true)
center("Eject the drive before unplugging.", 0.55, 21, false)
display:refreshFull(0, 0, width, height)
if display.waitForLast then display:waitForLast() end
print("VC TRANSFER FRAME")
