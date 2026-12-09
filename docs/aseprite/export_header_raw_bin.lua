-- export_header_raw_bin.lua
--
-- Header Byte Layout (10 bytes total):
-- Offset | Size | Type          | Description
-- -------+------+---------------+-------------------------------------------------
-- 0x00   | 5    | char[5]       | Magic signature in ASCII ("punch")
-- 0x05   | 2    | uint16_t (BE) | Canvas width (0-512)
-- 0x07   | 2    | uint16_t (BE) | Canvas height (0-512)
-- 0x09   | 1    | uint8_t       | Number of frames/tiles (0-255)
-- 0x0A   | n*w*h| uint8_t[]     | Contiguous strip of 8-bit indexed pixels (row-major)

local sprite = app.activeSprite
if not sprite then
  return app.alert("No active sprite open.")
end

if sprite.colorMode ~= ColorMode.INDEXED then
  return app.alert("Error: Sprite must be in Indexed color mode (8-bit).")
end

local width = sprite.width
local height = sprite.height
local frameCount = #sprite.frames

if width > 512 or height > 512 then
  return app.alert(string.format(
    "Error: Dimensions exceed max (512). Got width=%d, height=%d.",
    width, height
  ))
end

if frameCount > 255 then
  return app.alert(string.format(
    "Error: Frame count exceeds uint8_t max (255). Got frames=%d.",
    frameCount
  ))
end

local palette = sprite.palettes[1]
if palette and #palette < 256 then
  local choice = app.alert{
    title = "Palette Warning",
    text = string.format("Warning: Palette only has %d entries (expected 256). Export anyway?", #palette),
    buttons = { "Export Anyway", "Cancel" }
  }
  if choice ~= 1 then return end
end

local dlg = Dialog("Export Hydra Strip Binary")
dlg:file{ id="filepath", label="Save As:", save=true, filetypes={"bin", "raw"} }
dlg:button{ id="ok", text="Export", focus=true }
dlg:button{ id="cancel", text="Cancel" }
dlg:show()

if not dlg.data.ok or dlg.data.filepath == "" then return end

local file, err = io.open(dlg.data.filepath, "wb")
if not file then
  return app.alert("Failed to open file: " .. tostring(err))
end

-- 10-byte header: "punch" (5 bytes) + big-endian uint16 width (2 bytes) + big-endian uint16 height (2 bytes) + uint8 count (1 byte)
local header = "punch" .. string.pack(">I2I2B", width, height, frameCount)
local chunks = { header }

for _, frame in ipairs(sprite.frames) do
  local img = Image(sprite.spec)
  img:drawSprite(sprite, frame)

  for y = 0, height - 1 do
    for x = 0, width - 1 do
      local idx = img:getPixel(x, y) & 0xFF
      table.insert(chunks, string.char(idx))
    end
  end
end

local output = table.concat(chunks)
file:write(output)
file:close()

app.alert(string.format(
  "Exported %d bytes (%d frames of %dx%d).",
  #output, frameCount, width, height
))
