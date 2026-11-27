-- PhotoSS: photo mode in split screen (2026-11-27, Blur_test; asked for photos of the Blur 2 maps).
-- The pause menu script (Blur.exe, BZUI archive, Screens\Ingame\Paused.lua, Init) does, in split screen only:
--   GUI.locked_table[#GUI.locked_table + 1] = UIEnums.RwGameBranch.Photo
--   UIButtons.ChangeText(SCUI.name_to_id.RetryTitle, UIText.MP_SS_RETRY)
-- This plugin wraps UIButtons.ChangeText: right after that call (the split-screen branch), Photo is taken out of
-- GUI.locked_table again. Network races (LAN) keep their lock (other branch, untouched).
-- Untested: whether the photo camera copes with two viewports.
local M = {
	info = {
		name = "PhotoSS",
		description = "Photo mode in split screen",
		version = 0.1,
	},
}

local ORG_ChangeText = nil

function M.PushScreen(_screen)
	if ORG_ChangeText or not (UIButtons and UIButtons.ChangeText) then
		return
	end
	ORG_ChangeText = UIButtons.ChangeText
	UIButtons.ChangeText = function(id, text, ...)
		local r = ORG_ChangeText(id, text, ...)
		if UIText and text == UIText.MP_SS_RETRY and GUI and type(GUI.locked_table) == "table"
				and UIEnums and UIEnums.RwGameBranch then
			local photo = UIEnums.RwGameBranch.Photo
			for i = #GUI.locked_table, 1, -1 do
				if GUI.locked_table[i] == photo then
					table.remove(GUI.locked_table, i)
				end
			end
		end
		return r
	end
end

function M.init()
	return true
end

return M
