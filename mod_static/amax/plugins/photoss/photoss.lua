-- PhotoSS: photo mode in split screen and in network races (LAN), 2026-11-27, Blur_test (asked for photos of the
-- Blur 2 maps; in a LAN race the game keeps running behind the pause menu).
-- The pause menu script (Blur.exe, BZUI archive, Screens\Ingame\Paused.lua, Init) locks the Photo branch:
--   split screen:  GUI.locked_table += UIEnums.RwGameBranch.Photo
--   network race:  GUI.locked_table += Photo, Retry
-- then, in every case, calls NetRace.CanReturnPlayersToLobby() (only Paused.lua uses it). This plugin wraps that
-- call and takes Photo out of GUI.locked_table again; Retry stays locked.
-- Untested: the photo camera with two viewports, and in a running network race (the car keeps going).
local M = {
	info = {
		name = "PhotoSS",
		description = "Photo mode in split screen and LAN races",
		version = 0.2,
	},
}

local ORG = nil

local function unlock_photo()
	if not (GUI and type(GUI.locked_table) == "table" and UIEnums and UIEnums.RwGameBranch) then
		return
	end
	local photo = UIEnums.RwGameBranch.Photo
	for i = #GUI.locked_table, 1, -1 do
		if GUI.locked_table[i] == photo then
			table.remove(GUI.locked_table, i)
		end
	end
end

function M.PushScreen(_screen)
	if ORG or not (NetRace and NetRace.CanReturnPlayersToLobby) then
		return
	end
	ORG = NetRace.CanReturnPlayersToLobby
	local ok = pcall(function()
		NetRace.CanReturnPlayersToLobby = function(...)
			local r = ORG(...)
			unlock_photo()
			return r
		end
	end)
	if not ok then
		ORG = nil
	end
end

function M.init()
	return true
end

return M
