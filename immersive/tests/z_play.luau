vise.events.on("racemenu.cmd", function(p)
	local c = string.split(p.c, "\t")
	local t = if c[1] == "open" then "open\t1\n" elseif c[1] == "close" then "open\t0\nnotice\t0\n" else nil
	if t then vise.events.emit("racemenu.state", { n = math.random(1, 1e6), i = 1, of = 1, t = t }) end
end)
vise.events.on("racemenu.opened", function(q) vise.log("OPENED " .. tostring(q.mod) .. "/" .. tostring(q.page)) end)
vise.events.on("racemenu.closed", function(q) vise.log("CLOSED " .. tostring(q.mod)) end)
vise.events.on("racemenu.changed", function(q) vise.log("CHANGED " .. q.row .. " = " .. tostring(q.value) .. " " .. q.how) end)
vise.events.on("racemenu.pressed", function(q) vise.log("PRESSED " .. q.row) end)
vise.events.on("racemenu.say", function(q) vise.log("SAY " .. q.text) end)
local frame = 0
local plan = { [360] = "A", [400] = "RT", [430] = "A", [450] = "DPAD_DOWN", [470] = "DPAD_DOWN", [490] = "A",
	[560] = "DPAD_DOWN", [590] = "DPAD_RIGHT", [620] = "RT", [640] = "RT", [660] = "RT", [680] = "DPAD_RIGHT", [720] = "RT", [750] = "DPAD_DOWN", [780] = "DPAD_DOWN", [810] = "A",
	[840] = "RT", [860] = "RT", [890] = "DPAD_DOWN", [940] = "DPAD_RIGHT", [955] = "DPAD_RIGHT", [970] = "DPAD_RIGHT", [1060] = "Y", [1140] = "B" }
vise.on_tick(function()
	frame += 1
	for k, d in pairs({ [0] = true, [3] = false }) do
		local q = plan[frame - k]
		if q then vise.events.emit("test.pad", { b = q, on = d }) end
	end
end)
