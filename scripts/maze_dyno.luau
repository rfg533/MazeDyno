--!nonstrict
-- Maze Dyno by maze179: the app's icon on the phone when VISE runs the phone's home screen.
-- The app itself is MazeDyno.asi. This script only adds the icon and counts how often it was chosen.

local ICON = "maze_dyno.png"
local id, key, wait, said = nil, nil, 0, nil

local presses = vise.storage.get("presses")
if type(presses) ~= "number" then presses = 0 end

local function say(text)
	if text ~= said then
		said = text
		vise.log("[Maze Dyno] " .. text)
	end
end

local function add(phone)
	if key == nil then
		local ok, made, why = pcall(vise.gameui.picture_load, ICON)
		if not ok or type(made) ~= "string" then
			say("icon picture not ready: " .. tostring(why or made))
			return
		end
		key = made
	end
	local ok, new, why = pcall(phone.app_add, "maze_dyno", "Maze Dyno", key)
	if ok and type(new) == "number" and new > 0 then
		id = new
		say("icon added")
	else
		say("icon not added yet: " .. tostring(why or new))
	end
end

vise.on_tick(function(dt)
	wait -= dt or 0
	if wait > 0 then return end
	local g = vise.gameui
	if type(g) ~= "table" or type(g.phone) ~= "table" then return end
	if id == nil then
		wait = 2
		local ok, ready = pcall(g.available)
		if ok and ready == true then add(g.phone) end
		return
	end
	local ok, chosen, why = pcall(g.phone.app_poll, id)
	if ok and chosen == id then
		presses += 1
		vise.storage.set("presses", presses)
		say("chosen, press " .. presses)
	elseif ok and why == "not_found" then
		id = nil
	end
end)

vise.on_unload(function(reason)
	if reason == "shutdown" then return end
	if id ~= nil then pcall(vise.gameui.phone.app_remove, id) end
	if key ~= nil then pcall(vise.gameui.picture_release, key) end
end)
