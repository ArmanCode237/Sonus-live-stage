"""Live Stage React-only source & 16-program integration contract (v56).
This replaces legacy checks that referenced removed ui/js/*.js files.
Does not substitute for running the C++ realtime audio engine on target hardware.
"""
from pathlib import Path
import json
import re
root = Path(__file__).resolve().parents[1]

def read(path):
    return (root / path).read_text(encoding='utf-8')

# v56: global bank of 16 programs (two banks of 8). The shipped programs.json may still be an
# 8-slot bank: the app appends empty slots 9-16 on first start (backup programs_8slots_backup.json).
programs = json.loads(read('programs.json'))
assert isinstance(programs, list) and len(programs) in (8, 16)
assert [p['slot'] for p in programs] == list(range(1, len(programs) + 1))
assert all(p.get('empty') or (isinstance(p.get('params'), dict) and p.get('name')) for p in programs)
assert 'kProgramSlots = 16' in read('src/app/StageApp.h')
assert 'slots_backup.json' in read('src/app/StageApp.cpp')
assert 'std::clamp(body.value("slot", 0), 0, kProgramSlots - 1)' in read('src/app/routes/ProgramRoutes.cpp')
assert 'PROGRAM_SLOTS = 16' in read('webui/src/data/constants.ts')
program_view = read('webui/src/views/shared/Programs.tsx')
assert 'Array.from({ length: PROGRAM_BANK_SIZE }' in program_view
assert 'aria-pressed' in program_view and 'api.recallProgram' in program_view and 'api.storeProgram' in program_view
skin = read('webui/src/styles/pro-console.css')
assert re.search(r'\.pads\s*\{[^}]*grid-template-columns:repeat\(4', skin)
assert re.search(r'\.pads\s*\{[^}]*grid-template-rows:repeat\(2', skin)

# Single React surface, plus React router deep links served by C++.
assert (root/'ui/app/index.html').is_file()
assert (root/'ui/app/assets/app.js').is_file()
assert (root/'ui/app/assets/app.css').is_file()
assert not (root/'ui/index.html').exists()
assert not (root/'ui/js').exists()
assert not (root/'ui/css').exists()
assert 'set_mount_point("/app", reactAppDir)' in read('src/app/routes/PageRoutes.cpp')
assert 'install(DIRECTORY ui/app/ DESTINATION ui/app)' in read('CMakeLists.txt')
assert 'RealtimeLink' in read('webui/src/api/realtime.ts')
assert 'applyParamById' in read('src/app/routes/RealtimeRoutes.cpp')

# All pages share shell, controls and theme tokens.
for view in ['main/MainView', 'piano/PianoView', 'synth/SynthView', 'organ/OrganView',
             'fx/FxView', 'zones/ZonesView', 'library/LibraryView', 'settings/SettingsView']:
    assert (root/'webui/src/views'/f'{view}.tsx').is_file(), view
assert 'ParamKnob' in read('webui/src/ui/Knob.tsx')
assert 'ParamFader' in read('webui/src/ui/controls.tsx')
assert 'useParam' in read('webui/src/store/hooks.ts')
assert 'pro-console.css' in read('webui/src/main.tsx')

# Existing synth and racks are not replaced by frontend simulations.
synth = read('src/modules/StageSynthModule.cpp')
registry = read('src/core/WorkstationHost.cpp')
for name in ['sawLevel','pulseLevel','highpassHz','drive']:
    assert name in synth and name in registry, name
assert 'studioSet' in read('webui/src/views/fx/FxView.tsx')
print('PASS: React-only GUI, eight programs (2×4), DSP parameter bridge and all eight views')
