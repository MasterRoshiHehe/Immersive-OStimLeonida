import json, sys
def lua(v):
    if v is True: return "true"
    if v is False: return "false"
    if isinstance(v, (int, float)): return repr(v)
    if isinstance(v, str): return '"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else "".join("\\%03d" % b for b in c.encode()) for c in v) + '"'
    if isinstance(v, list): return "{" + ",".join(map(lua, v)) + "}"
    return "{" + ",".join(f"[{lua(k)}]={lua(x)}" for k, x in v.items()) + "}"
def feed(p): return "\n".join(f'T.listeners["{n}"]({lua(json.loads(j))})' for n, j in (l.rstrip("\n").split("\t", 1) for l in open(p, encoding="utf-8")))
print('''step(); answer()
local n0 = #T.logs
local function IDLE()
%s
end
local function SCENE()
%s
end
IDLE(); step()
check(#T.logs == n0, "no page and no row was refused: " .. table.concat(T.logs, "; ", n0 + 1))
local function up(page) T.listeners["racemenu.open"]({ mod = "lewd_mode", page = "lewd_mode/" .. page }); step(); answer(); for _ = 1, 20 do step() end end
up("scene")
check(ui.open and Addon.solo ~= nil and #tabs == 10, "its own menu with ten tabs: " .. table.concat(tabs, "|"))
shoot("idle-1-scene")
press("DPAD_DOWN"); press("DPAD_DOWN"); press("A"); step()
press("RT"); shoot("idle-2-animations")
press("A"); step(); check(ui.pick ~= nil and #ui.pick.names == 1100, "all scenes are in the list: " .. (ui.pick and #ui.pick.names or 0)); shoot("idle-3-list"); press("B"); step()
for i = 3, 10 do press("RT"); shoot("idle-" .. i .. "x-" .. Addon.at.id) end
T.told = {}
press("A"); for _ = 1, 10 do step() end; check(Addon.at.id == "set0" and #rows == 14, "a page of settings below it"); shoot("set0"); press("B"); check(Addon.at.id == "settings", "back")
press("RT"); check(Addon.at.id == "scene", "round")
local at = ui.sel
SCENE(); step(); step()
check(not string.find(table.concat(T.logs, ";"), "refused"), "nothing refused in a scene: " .. table.concat(T.logs, "; ", n0 + 1))
shoot("scene-1")
for i = 2, 9 do press("RT"); shoot("scene-" .. i .. "-" .. Addon.at.id) end
check(ui.open, "still open")
print(if fails == 0 then "ALL OK" else fails .. " FAILED")''' % (feed(sys.argv[1]), feed(sys.argv[2])))
