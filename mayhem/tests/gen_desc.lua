-- unlua_host gen_desc.lua <proto> <out.h> <out.bin>: compile <proto> with the bundled pure-Lua
-- protoc.lua into a FileDescriptorSet and emit it as a C array (and the raw bytes, for seeds).
local proto, out_h, out_bin = ...
local protoc = require "protoc"
local f = assert(io.open(proto, "rb")); local text = f:read("a"); f:close()
local p = protoc.new()
local desc = assert(p:compile(text, "fuzz.proto"))
local o = assert(io.open(out_h, "wb"))
o:write("#pragma once\nstatic const unsigned char kFuzzDesc[] = {")
for i = 1, #desc do
  if (i - 1) % 16 == 0 then o:write("\n ") end
  o:write(string.format(" 0x%02x,", desc:byte(i)))
end
o:write(string.format("\n};\nstatic const unsigned long kFuzzDescLen = %d;\n", #desc))
o:close()
if out_bin then local b = assert(io.open(out_bin, "wb")); b:write(desc); b:close() end
