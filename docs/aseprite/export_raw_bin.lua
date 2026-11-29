local sprite = app.activeSprite
if not sprite then
  return app.alert("No active sprite open.")
end

if sprite.colorMode ~= ColorMode.INDEXED then
  return app.alert("Sprite must be in Indexed color mode.")
end

-- Ask where to save the .bin file
local dlg = Dialog("Export Raw 8-Bit Binary")
dlg:file{ id="filepath", label="Save As:", save=true, filetypes={"bin", "raw"} }
dlg:button{ id="ok", text="Export", focus=true }
dlg:button{ id="cancel", text="Cancel" }
dlg:show()

if not dlg.data.ok or dlg.data.filepath == "" then return end

-- Flatten visible layers of the current frame into one image buffer
local img = Image(sprite.spec)
img:drawSprite(sprite, app.activeFrame)

-- Write raw bytes row-by-row (top-to-bottom, left-to-right)
local file, err = io.open(dlg.data.filepath, "wb")
if not file then
  return app.alert("Failed to open file: " .. tostring(err))
end

local bytes = {}
for y = 0, img.height - 1 do
  for x = 0, img.width - 1 do
    -- In Indexed mode, getPixel() returns the exact palette index (0-255)
    -- Empty/transparent pixels automatically return the sprite's transparent index (0)
    local idx = img:getPixel(x, y) & 0xFF
    table.insert(bytes, string.char(idx))
  end
end

file:write(table.concat(bytes))
file:close()

app.alert("Exported " .. #bytes .. " bytes successfully!")
