-- Immersive OStim: the excitement bars under the game's own bars. Only draws; immersive_ostim.asi decides.
-- SPDX-License-Identifier: GPL-3.0-only
local ui = vise.ui
local bars = {}                      -- what was said last
local bars_on, heard, ticked = false, -100, -100
local shown = {}                     -- the bars' values as drawn, moving towards the real ones
local bars_a, last, missed = 0, nil, 0

vise.events.on("immersive_ostim.bars", function(d)
	if type(d) == "table" then
		heard = vise.time.clock()
		bars_on = d.on == true
		bars = if type(d.bars) == "table" then d.bars else {}
	end
end)
vise.on_tick(function()
	ticked = vise.time.clock()
end)

local function image(name, x, y, w, h, r, g, b, a)
	if not ui.draw_image("immersive_ostim/" .. name .. ".png", x, y, w, h, r, g, b, a) then
		missed += 1 -- a few are normal while they load
		if missed == 300 then
			vise.log("immersive_ostim: picture not drawn: " .. name)
		end
	end
end

-- ---------------------------------------------------------------- the bars, measured from the game's own at 1080p
local EDGE, DISC = { 32 / 255, 32 / 255, 44 / 255 }, { 65 / 255, 63 / 255, 56 / 255 }
local WOMAN, MAN = { 0xD9 / 255, 0x6F / 255, 0x96 / 255 }, { 0x6E / 255, 0x9E / 255, 0xD8 / 255 }

-- Straight under the game's three bars; under hunger and thirst when Immersive Needs is there, also while those are
-- faded out, so that nothing jumps when they come and go.
local GAME_ROWS = 3
local _, NEEDS = pcall(function() return require("immersive_needs_settings") :: any end)
local first_row, looked = GAME_ROWS, -100
local function find_place(now)
	if now - looked < 2 then
		return
	end
	looked = now
	first_row = GAME_ROWS
	local ok, there = pcall(vise.exports.call, "immersive_needs.get") -- nil: switched off; an error: not installed
	if not ok or type(there) ~= "table" then
		return
	end
	local set = if type(NEEDS) == "table" then NEEDS else { hunger = true, thirst = true }
	if math.abs(tonumber(set.bars_right) or 0) >= 100 then
		return -- they were moved to another place on the screen
	end
	local rows = (if set.hunger == true then 1 else 0) + (if set.thirst == true then 1 else 0)
	first_row = math.max(GAME_ROWS, GAME_ROWS + rows + (tonumber(set.bars_down) or 0) / 30)
end

local function bar(row, u, b, v, a, now)
	local c = if b.f == 1 then WOMAN else MAN
	local cr, cg, cb, glow = c[1], c[2], c[3], 1
	if b.c == 1 then
		glow = 0.75 + 0.25 * math.cos(now * 2 * math.pi * 1.6)
	elseif v >= 85 then
		glow = 0.86 + 0.14 * math.cos(now * 2 * math.pi * 0.8)
	end
	local top = (23 + 30 * row) * u
	local d, e = math.round(25.9 * u), 1.5 * u
	local x, y = math.round(29.6 * u), math.round(top)
	ui.draw_rect(x, y, d, d, EDGE[1], EDGE[2], EDGE[3], a, d / 2)
	ui.draw_rect(x + e, y + e, d - 2 * e, d - 2 * e, DISC[1], DISC[2], DISC[3], a, (d - 2 * e) / 2)
	local i = 15 * u
	image(if b.f == 1 then "woman" else "man", x + d / 2 - i / 2, y + d / 2 - i / 2, i, i, cr, cg, cb, a * glow)
	local bx, by, bw, bh, k = math.round(59.8 * u), math.round(top + 5.07 * u), math.round(168 * u), math.round(15.75 * u), 1.15 * u
	ui.draw_rect(bx, by, bw, bh, EDGE[1], EDGE[2], EDGE[3], a)
	ui.draw_rect(bx + k, by + k, bw - 2 * k, bh - 2 * k, (cr + EDGE[1]) / 2, (cg + EDGE[2]) / 2, (cb + EDGE[3]) / 2, a)
	if v > 0 then
		ui.draw_rect(bx + k, by + k, (bw - 2 * k) * math.min(v, 100) / 100, bh - 2 * k, cr, cg, cb, a * glow)
	end
end

ui.on_hud(function()
	local now = vise.time.clock()
	local dt = math.min(now - (last or now), 0.1)
	last = now
	local alive = now - heard < 2.5 and now - ticked < 0.3 -- no tick: the game is paused
	local want = if alive and bars_on and #bars > 0 then 1 else 0
	bars_a = if alive then math.clamp(bars_a + (if want == 1 then dt else -dt) * 4, 0, 1) else 0
	if bars_a <= 0 then
		return
	end
	local _, vh = ui.viewport_size()
	if not vh or vh <= 0 then
		return
	end
	local u = math.max(0.5, vh / 1080)
	find_place(now)
	for i, b in bars do
		local v = b.v / 2
		local s = shown[i]
		s = if not s or s.n ~= b.n then { n = b.n, v = v } else s
		s.v += (v - s.v) * math.min(1, dt * 8)
		shown[i] = s
		bar(first_row + i - 1, u, b, s.v, bars_a, now)
	end
end)
