local t = {}
for i = 1, 10 do t[#t+1] = string.format("%d:%s", i, ("x"):rep(i)) end
local s = table.concat(t, ",")
local n = 0
for w in s:gmatch("%d+") do n = n + tonumber(w) end
assert(utf8.len("h\u{e9}") == 2)
local co = coroutine.wrap(function(a) return coroutine.yield(a) * 2 end)
co(1); co(2)
return string.pack("<i4d", n, math.pi):len()
