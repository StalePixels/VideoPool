-- A probe of run.py. It does the lines of VP_STEPS, and writes to VP_OUT. A line is
--   T press KEYS       T is ticks of the program's clock since it began. KEYS as in
--                      test/spectrum: ^ CAPS SHIFT, # ENTER, $ SYMBOL SHIFT, _ SPACE
--   T release
--   T poke NAME OFFSET HEX
--   T show NAME LENGTH          writes the bytes of a variable in main memory
--   T ram PAGE OFFSET LENGTH    writes bytes of an 8K page
--   T name TEXT                 writes TEXT, for the test that reads the file
--   T from NAME                 T of the next lines is from the moment this byte is not 0
--   T until NAME VALUE          the clock stops until the byte is VALUE
--   T log NAME LENGTH           writes the variable at each tick from now on
--   T snap NAME                 a picture, in the folder snap of the run
--   T time                      writes the machine's time in seconds
--   T end
-- With VP_60=1 the machine goes to 60 Hz before the program starts.
local pinesy = ...
local out = assert(io.open(os.getenv("VP_OUT"), "w"))
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local at = {}
for l in io.lines(os.getenv("VP_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local steps = {}
for l in io.lines(os.getenv("VP_STEPS")) do
    local t, op, rest = l:match("^(%d+)%s+(%S+)%s*(.*)$")
    if t then steps[#steps + 1] = { t = tonumber(t), op = op, rest = rest } end
end
local rows = { [0] = "^ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "#LKJH", "_$MNB" }
local bits = { [0] = 0, 0, 0, 0, 0, 0, 0, 0 }
local function press(keys)
    for r = 0, 7 do
        bits[r] = 0
        for b = 1, 5 do
            if keys:find(rows[r]:sub(b, b), 1, true) then bits[r] = bits[r] | 1 << (b - 1) end
        end
    end
end
local function hex(a, n)
    local s = {}
    for k = 0, n - 1 do s[#s + 1] = string.format("%02x", mem:read_u8(a + k)) end
    return table.concat(s)
end
P = { clock = 0, step = 1, started = false }
local function begin()
    P.port = cpu.spaces["io"]:install_read_tap(0, 0xffff, "keys", function(a, d)
        if a & 0xff == 0xfe then
            local v = 255
            for r = 0, 7 do if a & (0x100 << r) == 0 then v = v & ~bits[r] end end
            return v
        end
    end)
end
local last = 0
local logs = {}
P.frame = emu.add_machine_frame_notifier(function()
    if not P.started then
        if os.getenv("VP_60") and not P.sixty and m.time:as_double() > 7.2 then
            local io_ = cpu.spaces["io"]
            local was = io_:read_u8(0x243b)
            io_:write_u8(0x243b, 5)
            io_:write_u8(0x253b, io_:read_u8(0x253b) | 4)
            io_:write_u8(0x243b, was)
            P.sixty = true
        end
        local v = mem:read_u8(at.ticks)
        if v ~= 0 and mem:read_u8(at.program_runs) == 0xA5 then P.started = true; last = v; begin() end
        return
    end
    local now = mem:read_u8(at.ticks)
    P.clock = P.clock + ((now - last) & 255)
    last = now
    for _, l in ipairs(logs) do out:write("L ", P.clock, " ", l[1], " ", hex(at[l[1]], l[2]), "\n") end
    while P.step <= #steps do
        local s = steps[P.step]
        if s.t > P.clock then break end
        if s.op == "until" then
            local n, v = s.rest:match("(%S+)%s+(%S+)")
            if mem:read_u8(at[n]) ~= tonumber(v) then P.clock = s.t; break end
        end
        P.step = P.step + 1
        if s.op == "press" then press(s.rest)
        elseif s.op == "release" then press("")
        elseif s.op == "poke" then
            local n, o, h = s.rest:match("(%S+)%s+(%S+)%s+(%x+)")
            for k = 1, #h, 2 do mem:write_u8(at[n] + tonumber(o) + (k - 1) // 2, tonumber(h:sub(k, k + 1), 16)) end
        elseif s.op == "show" then
            local n, k = s.rest:match("(%S+)%s+(%S+)")
            out:write("S ", P.clock, " ", n, " ", hex(at[n], tonumber(k)), "\n")
        elseif s.op == "ram" then
            local p, o, k = s.rest:match("(%S+)%s+(%S+)%s+(%S+)")
            local b = {}
            for c in pinesy.ram_read(0x40000 + tonumber(p) * 0x2000 + tonumber(o), tonumber(k)):gmatch(".") do b[#b + 1] = string.format("%02x", c:byte()) end
            out:write("R ", P.clock, " ", table.concat(b), "\n")
        elseif s.op == "time" then out:write("T ", P.clock, " ", m.time:as_double(), "\n")
        elseif s.op == "name" then out:write("N ", P.clock, " ", s.rest, "\n")
        elseif s.op == "log" then
            local n, k = s.rest:match("(%S+)%s+(%S+)")
            if tonumber(k) == 0 then logs = {} else logs[#logs + 1] = { n, tonumber(k) } end
        elseif s.op == "from" then
            if mem:read_u8(at[s.rest]) == 0 then P.step = P.step - 1; P.clock = s.t; break end
            P.clock = 0
        elseif s.op == "snap" then m.screens[":screen"]:snapshot(string.format("%05d-%s.png", P.clock, s.rest)); out:write("P ", P.clock, " ", s.rest, "\n")
        elseif s.op == "end" then out:write("PASS\n"); out:close(); P.frame = nil; m:exit(); return end
    end
end)
