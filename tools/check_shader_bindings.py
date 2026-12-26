#!/usr/bin/env python3
# Two variables of a compiled shader on one binding of one set: a number
# given by hand that was not moved when a texture was added before it (the
# lights' buffers after a shader's textures: LIGHT_BINDING). The driver is
# not bound to tell; what such a shader reads is not defined.
# And a vertex shader's buffers that do not come right after its textures
# (DRAW_ORDER_BINDING left as it was when two textures went: the plants read
# the draws' order from where nothing was bound).
# After make shaders:  tools/check_shader_bindings.py [data/shaders/spirv]
import collections
import glob
import re
import subprocess
import sys

directory = sys.argv[1] if len(sys.argv) > 1 else "data/shaders/spirv"
found = 0
moved = 0
files = sorted(glob.glob(directory + "/*.spv"))
for path in files:
	text = subprocess.run(["spirv-dis", path], capture_output=True, text=True, check=True).stdout
	bindings = {m.group(1): int(m.group(2)) for m in re.finditer(r"OpDecorate (%\S+) Binding (\d+)", text)}
	sets = {m.group(1): int(m.group(2)) for m in re.finditer(r"OpDecorate (%\S+) DescriptorSet (\d+)", text)}
	names = {m.group(1): m.group(2) for m in re.finditer(r'OpName (%\S+) "([^"]*)"', text)}
	# (a block without a name of its own: its type's)
	pointers = {m.group(1): m.group(2) for m in re.finditer(r"(%\S+) = OpVariable (%\S+)", text)}
	pointed = {m.group(1): m.group(2) for m in re.finditer(r"(%\S+) = OpTypePointer \S+ (%\S+)", text)}
	slots = collections.defaultdict(list)
	for variable, binding in bindings.items():
		name = names.get(variable) or names.get(pointed.get(pointers.get(variable))) or variable
		slots[(sets.get(variable), binding)].append(name)
	for (set_number, binding), variables in sorted(slots.items()):
		if len(variables) > 1:
			print("%s: set %s binding %d holds %s" % (path.split("/")[-1], set_number, binding, ", ".join(variables)))
			found += 1
	if ".vert" in path:
		classes = {m.group(1): m.group(2) for m in re.finditer(r"(%\S+) = OpVariable %\S+ (\S+)", text)}
		blocks = set(re.findall(r"OpDecorate (%\S+) BufferBlock", text))
		textures = [b for v, b in bindings.items() if sets.get(v) == 0 and classes.get(v) == "UniformConstant"]
		buffers = [b for v, b in bindings.items() if sets.get(v) == 0 and (classes.get(v) == "StorageBuffer"
			or pointed.get(pointers.get(v)) in blocks)]
		wanted = max(textures) + 1 if textures else 0
		if buffers and min(buffers) != wanted:
			print("%s: its first buffer is at binding %d, its textures end at %d" % (path.split("/")[-1], min(buffers), wanted - 1))
			moved += 1
print("%d shaders checked, %d bindings held twice, %d vertex shaders' buffers out of place" % (len(files), found, moved))
sys.exit(1 if found or moved else 0)
