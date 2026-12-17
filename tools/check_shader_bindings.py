#!/usr/bin/env python3
# Two variables of a compiled shader on one binding of one set: a number
# given by hand that was not moved when a texture was added before it (the
# lights' buffers after a shader's textures: LIGHT_BINDING). The driver is
# not bound to tell; what such a shader reads is not defined.
# After make shaders:  tools/check_shader_bindings.py [data/shaders/spirv]
import collections
import glob
import re
import subprocess
import sys

directory = sys.argv[1] if len(sys.argv) > 1 else "data/shaders/spirv"
found = 0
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
print("%d shaders checked, %d bindings held twice" % (len(files), found))
sys.exit(1 if found else 0)
