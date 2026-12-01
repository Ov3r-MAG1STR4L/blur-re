-- Railgun: a "Railgun On / Off" row in the custom race Power-up Options (test copy only, with railgun.dll).
-- The game's screen (Blur.exe BZUI, Screens\Multiplayer\Shared\MpCustomRacePowerups.lua) builds its right column
-- with CustomRace_SetupToggle(GUI.table_id, option, text, icon, "perk_icons") for Random (3), Shunt (10) and
-- Shield (9); the 4th place is free. We add our row (option 12) right after the Shield's AddTableRow, keep the
-- choice in UIGlobals.CustomRaceSettings.powerups.railgun, and hand it to railgun.dll when the race is set up
-- (Amax.SetupRace) through package.loadlib (two exported functions, no argument).
--
-- STAB-08 (railgun only kept): each custom race screen calls Amax.SetupRace when it is left, and rebuilds
-- UIGlobals.CustomRaceSettings from the game's stored settings when it is entered (MpGuiBank.lua,
-- Mp_ReadCustomRaceSettings). For "railgun only" we store Bolt + random power-ups in the game (see below), so that
-- rebuilt table used to read as "Bolt chosen" and the next SetupRace switched the dll back to "on". The user's own
-- choice is now kept here (`user`), taken only from the power-up screen itself, and put back into every rebuilt
-- table; the injected values never reach the Lua table outside the SetupRace call.
--
-- STAB-10: the dll's three switches are resolved once at the menu and kept (see load_dll).
local M = {
	info = {
		name = "Railgun",
		description = "Railgun On / Off in the custom race power-up options",
		version = 0.3,
	},
}

local RAIL = 12
local DLL = ".\\amax\\dlls\\railgun.dll"
local wrapped = false
local rail_id = nil

-- The user's power-up choice, nil until known: { railgun = bool, random = value, vanilla = { bolt = bool, ... } }.
-- Written only from a table the game filled from the user's buttons (power-up screen) or before any injection.
local user = nil

local function settings()
	local s = UIGlobals and UIGlobals.CustomRaceSettings
	if s and s.powerups and s.powerups.railgun == nil then
		s.powerups.railgun = true
	end
	return s
end

local VANILLA = { "bolt", "shock", "mine", "nitro", "barge", "shield", "shunt", "repair" }

-- all the values of a call, nils included (Lua 5.1 has no table.pack)
local function pack(...)
	return { n = select("#", ...), ... }
end

-- STAB-10: DLL is a path relative to the process's current folder; it works at the menu but no longer once a race
-- has loaded (P0 session: 7 calls at the menu, then none reached the dll). The three switches are resolved together,
-- once, at the first screen (load_dll from wrap) and kept: railgun.dll is pinned, so they stay valid.
local fns = nil

local function load_dll()
	if fns then return true end
	if not (package and package.loadlib) then
		print_api("railgun: no package.loadlib, the switch cannot reach railgun.dll")
		return false
	end
	local t = {}
	for _, m in ipairs({ "on", "off", "only" }) do
		local f, err = package.loadlib(DLL, "railgun_" .. m)
		if not f then
			print_api("railgun: " .. tostring(err))
			return false
		end
		t[m] = f
	end
	fns = t
	return true
end

local function tell_dll(mode)
	if load_dll() then
		fns[mode]()
	else
		print_api("railgun: mode " .. mode .. " not sent, railgun.dll not reached")
	end
end

-- keep the user's choice (s holds real choices: read from the power-up buttons, or never injected yet)
local function capture(s)
	local v = {}
	for _, k in ipairs(VANILLA) do
		v[k] = s.powerups[k] and true or false
	end
	user = { railgun = s.powerups.railgun ~= false, random = s.random_powerups, vanilla = v }
end

-- put the user's choice back into a table rebuilt by the game from its stored (possibly injected) settings;
-- every other field (city, route, laps, class, AI...) is left as the game wrote it
local function restore_user(s)
	if not (user and s and s.powerups) then
		return
	end
	for _, k in ipairs(VANILLA) do
		s.powerups[k] = user.vanilla[k]
	end
	s.random_powerups = user.random
	s.powerups.railgun = user.railgun
end

local function add_row(table_id)
	local s = settings()
	local text = (UIText and (UIText.CMN_SUPER_SHIELD or UIText.MP_POWERUP_BOLT))
	rail_id = CustomRace_SetupToggle(table_id, RAIL, text, "perk_bolt", "perk_icons")
	GUI.options.railgun = RAIL
	GUI.powerups[RAIL] = rail_id
	UIButtons.SetSelection(rail_id, BoolToNumber(s == nil or s.powerups.railgun))
	CustomRace_SetupPowerupIcon(rail_id, "Shield_Glow")
end

-- MpGuiBank's globals, wrapped once each; wrapped again only if the game defines them anew (never stacked:
-- a global that is already our wrapper is left alone)
local our_read, our_reset = nil, nil

local function hook_bank()
	if type(Mp_ReadCustomRaceSettings) == "function" and Mp_ReadCustomRaceSettings ~= our_read then
		local base = Mp_ReadCustomRaceSettings
		our_read = function(...)
			local r = pack(base(...))
			restore_user(UIGlobals and UIGlobals.CustomRaceSettings)
			return unpack(r, 1, r.n)
		end
		Mp_ReadCustomRaceSettings = our_read
	end
	if type(Mp_ResetCustomRace) == "function" and Mp_ResetCustomRace ~= our_reset then
		local base = Mp_ResetCustomRace
		our_reset = function(...)
			user = nil                                  -- back to the game's defaults: forget the old choice
			return base(...)
		end
		Mp_ResetCustomRace = our_reset
	end
end

local function wrap()
	if wrapped or not (UIButtons and UIButtons.AddTableRow and Amax and Amax.SetupRace) then
		return
	end
	wrapped = true
	load_dll()                                      -- first screen (menu): the relative path still works
	local org_row = UIButtons.AddTableRow
	local busy = false
	UIButtons.AddTableRow = function(table_id, node, option, ...)
		local r = org_row(table_id, node, option, ...)
		if not busy and GUI and GUI.options and GUI.powerups and GUI.options.shield == option
			and GUI.table_id == table_id and GUI.powerups[RAIL] == nil and CustomRace_SetupToggle then
			busy = true
			pcall(add_row, table_id)
			busy = false
		end
		return r
	end
	local org_setup = Amax.SetupRace
	Amax.SetupRace = function(s, ...)
		if rail_id and GUI and GUI.powerups and GUI.powerups[RAIL] == rail_id and s and s.powerups then
			-- leaving the power-up screen: s was just filled from its buttons, the user's real choice
			local ok, v = pcall(UIButtons.GetSelection, rail_id)
			if ok then s.powerups.railgun = NumberToBool(v) end
			capture(s)
		else
			restore_user(s)                             -- other screens: the user's choice, never the injected one
		end
		local on = not (s and s.powerups and s.powerups.railgun == false)
		local any = false
		for _, k in ipairs(VANILLA) do
			if s and s.powerups and s.powerups[k] then any = true end
		end
		if on and not any and s and s.powerups then
			-- railgun only (v8 behaviour, restored by STAB-02): the game turns every power-up off when the 8 of its
			-- own are off (CustomRace.cpp: mPickupsEnabled), so the Bolt goes on behind the scenes, every position
			-- draws (random power-ups), and the dll refuses every type but the railgun. These two values are only
			-- in the game's stored settings; the Lua table gets the user's values back right after the call, even
			-- if the call fails. LAN clients: not validated (no real test with two machines).
			if not user then capture(s) end           -- first time, nothing injected yet: s is the user's choice
			local bolt, random = s.powerups.bolt, s.random_powerups
			s.powerups.bolt, s.random_powerups = true, 1
			tell_dll("only")
			local r = pack(pcall(org_setup, s, ...))
			s.powerups.bolt, s.random_powerups = bolt, random
			if not r[1] then
				error(r[2], 0)                          -- same error as before, settings already restored
			end
			return unpack(r, 2, r.n)
		end
		tell_dll(on and "on" or "off")
		return org_setup(s, ...)
	end
end

function M.PushScreen(_screen) wrap() hook_bank() end
function M.GoScreen(_screen, _opts) wrap() hook_bank() end

function M.init()
	return true
end

return M
