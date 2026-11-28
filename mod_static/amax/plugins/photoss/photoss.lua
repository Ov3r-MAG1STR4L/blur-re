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
		description = "Photo mode in split screen and network races, H hides the interface, G race <-> drone (names shown)",
		version = 0.6,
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

-- G drone over the race HUD (v0.6, 2026-11-28): the photo camera is started from the HUD itself (Amax.StartPhotoCam,
-- what PhotoMode.lua's Init does, without its Pause message: sound and car controls stay), so the HUD's name tags
-- above the other cars (UIAiHud gadget AIHud_Main, drawn from the camera actually shown) follow the drone. What
-- belongs to the player's own car is hidden: the 3D HUD (speed, map, place, power-ups) and, in the 2D HUD, the
-- mirror, fan messages, rank up, challenges, jump the gun. The photo screen's effects are not there (pause menu ->
-- Photo still gives them). false = G opens the photo screen as in v0.5.
local DRONE_OVER_HUD = true
local drone_hud, hidden_ids = false, {}

local function hud_hide(on)
	if not on then
		for _, id in ipairs(hidden_ids) do pcall(UIButtons.SetActive, id, true) end
		hidden_ids = {}
		return
	end
	hidden_ids = {}
	local function hide(id)
		if id and id ~= 0 then
			local ok, act = pcall(UIButtons.IsActive, id)
			if ok and act ~= false then
				pcall(UIButtons.SetActive, id, false)
				hidden_ids[#hidden_ids + 1] = id
			end
		end
	end
	if type(GUI) ~= "table" then return end
	for _, id in ipairs(GUI.safe_3d_ids or {}) do hide(id) end
	for i, inter in ipairs(GUI.inter_2d_ids or {}) do
		local ok, m = pcall(UIButtons.FindChildByName, inter, "Mirror_Root")
		if ok then hide(m) end
		if GUI.mp_fan_msg_root then hide(GUI.mp_fan_msg_root[i]) end
	end
	if GUI.mp_rank_up_ids then hide(GUI.mp_rank_up_ids.root) end
	if GUI.mp_challenge_complete_ids then hide(GUI.mp_challenge_complete_ids.root) end
	hide(GUI.jump_the_gun_standalone_ID)
end

local function drone_hud_start()
	if not (Amax and Amax.StartPhotoCam) then return end
	pcall(Amax.StartPhotoCam)
	hud_hide(true)
	drone_hud = true
end

local function drone_hud_stop(restore)
	if not drone_hud then return end
	drone_hud = false
	if Amax and Amax.EndPhotoCam then pcall(Amax.EndPhotoCam) end
	if Camera_UseInGame then pcall(Camera_UseInGame) end
	if restore then hud_hide(false) else hidden_ids = {} end
end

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
			if screen == "ingame\\hud.lua" and DRONE_OVER_HUD then
				if drone_hud then drone_hud_stop(true) else drone_hud_start() end
			elseif screen == "ingame\\hud.lua" then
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
		if screen ~= "ingame\\hud.lua" then drone_hud_stop(false) end   -- pause, results: back to the car camera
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
