-- Deterministic mixed workload: recursion, tables, strings, closures, sorting.
local function fib(n) if n < 2 then return n end return fib(n - 1) + fib(n - 2) end
local function tables(n)
  local t, s = {}, 0
  for i = 1, n do t[i] = (i * 7919) % 1000 end
  for i = 1, n do s = s + t[i] end
  local h = {}
  for i = 1, n do local k = "k" .. (i % 5000); h[k] = (h[k] or 0) + i end
  for k, v in pairs(h) do s = s + v % 97 + #k end
  return s
end
local function strings(n)
  local parts = {}
  for i = 1, n do parts[#parts + 1] = "item" .. i .. ":" .. (i * 31 % 1000) end
  local j = table.concat(parts, ",")
  local c = 0
  for a, b in j:gmatch("item(%d+)7:(%d%d)") do c = c + #a + b:byte(1) end
  local u = j:upper():sub(1, 100000)
  return #j + c + #u + select(2, j:gsub("9", "x"))
end
local function closures(n)
  local fs = {}
  for i = 1, 64 do fs[i] = function(k) return (k * i) % 1009 end end
  local s = 0
  for i = 1, n do s = s + fs[(i % 64) + 1](i) end
  return s
end
local function sorting(n)
  local a, x = {}, 12345
  for i = 1, n do x = (x * 1103515245 + 12345) % 2147483648; a[i] = x % 100000 end
  table.sort(a)
  local s = 0
  for i = 1, n, 97 do s = s + a[i] end
  return s
end
local function objects(n)
  local Vec = {}; Vec.__index = Vec
  local function new(x, y) return setmetatable({x = x, y = y}, Vec) end
  function Vec:add(o) return new(self.x + o.x, self.y + o.y) end
  local v, s = new(0, 0), 0
  for i = 1, n do v = v:add(new(i % 8, (i // 8) % 8)); s = (s + v.x * 3 + v.y) % 1000003 end
  return s
end
local function floats(n)
  local s = 0.0
  for i = 1, n do s = s + math.sin(i * 0.001) * math.sqrt(i) end
  return string.format("%.6f", s)
end
print(fib(30), tables(1000000), strings(200000), closures(5000000), sorting(500000), objects(2000000), floats(3000000))
