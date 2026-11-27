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
		description = "Photo mode in split screen and LAN races, H hides the interface, G race <-> drone",
		version = 0.5,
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

-- G: race <-> drone (photocam.dll arms its drone on the same key, DroneKey=71). From the race HUD the photo mode
-- opens directly (PhotoMode.lua Init pauses the game and starts the photo camera, as from the pause menu); from the
-- photo mode, back to the HUD, then what Paused.lua does when it resumes a race: UnPause message, Camera_UseInGame.
local DRONE_KEY = "CMN_G"
local screen, unpause_in, sound_in = "", -1, -1

local function back_to_race()
	pcall(GoScreen, "Ingame\\HUD.lua")
	unpause_in = 2                                   -- once the photo screen has ended (EndPhotoCam)
end

local function tick()
	if unpause_in >= 0 then
		if unpause_in == 0 then
			if Amax and UIEnums then pcall(Amax.SendMessage, UIEnums.GameFlowMessage.UnPause) end
			if Camera_UseInGame then pcall(Camera_UseInGame) end
		end
		unpause_in = unpause_in - 1
	end
	-- drone opened with G: PhotoMode.lua's Init pauses the game, which also stops the game sound (2026-11-27);
	-- a LAN race runs on anyway. Undone a few frames later so the drone flies with the game's sound.
	if sound_in >= 0 then
		if sound_in == 0 and screen == "ingame\\photomode.lua" and Amax and UIEnums then
			pcall(Amax.SendMessage, UIEnums.GameFlowMessage.UnPause)
		end
		sound_in = sound_in - 1
	end
	if not (UIButtons and UIButtons.GetKeyInput) then return end
	local ok, key = pcall(UIButtons.GetKeyInput)
	key = ok and tostring(key or "") or ""
	if key ~= last_key then
		last_key = key
		if key == HIDE_KEY then show_ui(hidden) end
		if key == DRONE_KEY then
			if screen == "ingame\\hud.lua" then
				pcall(GoScreen, "Ingame\\PhotoMode.lua")
				sound_in = 3
			elseif screen == "ingame\\photomode.lua" then
				back_to_race()
			end
		end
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

function M.GoScreen(new_screen, context)
	wrap_frame()
	local ctx = type(UIEnums) == "table" and UIEnums.Context
	if context == nil or type(ctx) ~= "table" or context == ctx.Main then   -- a popup over the HUD keeps it
		screen = string.lower(tostring(new_screen))
	end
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
