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
		description = "Photo mode in split screen and LAN races, H hides the interface",
		version = 0.3,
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

-- H: hide / show the whole interface (race HUD, photo screen), as PhotoMode.lua itself does while it takes a photo
-- (UISystem.Render(false)). Keys polled like musicctl (UIButtons.GetKeyInput, a held key keeps its value). Any
-- screen change shows the interface again (a menu must never stay invisible).
local HIDE_KEY = "CMN_H"
local hidden, last_key, wrapped = false, "", false

local function show_ui(on)
	if UISystem and UISystem.Render then pcall(UISystem.Render, on) end
	hidden = not on
end

local function tick()
	if not (UIButtons and UIButtons.GetKeyInput) then return end
	local ok, key = pcall(UIButtons.GetKeyInput)
	key = ok and tostring(key or "") or ""
	if key ~= last_key then
		last_key = key
		if key == HIDE_KEY then show_ui(hidden) end
	end
end

local function wrap_frame()
	if wrapped or type(FrameUpdate_Wrapper) ~= "function" then return end
	wrapped = true
	local org = FrameUpdate_Wrapper
	FrameUpdate_Wrapper = function(...)
		local r = org(...)
		pcall(tick)
		return r
	end
end

function M.GoScreen(_screen, _context)
	wrap_frame()
	if hidden then show_ui(true) end
end

function M.PushScreen(_screen)
	M.GoScreen(_screen)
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
