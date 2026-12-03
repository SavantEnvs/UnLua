local mt = {__index = function(t, k) return k * 2 end, __add = function(a, b) return 1 end}
local o = setmetatable({}, mt)
local x = o[21] + (o + o)
goto done
::done::
return select("#", pcall(error, {x}))
