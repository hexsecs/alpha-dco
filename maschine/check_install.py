"""Smoke-test resource preparation using only synthetic anchors."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import sys

from prepare import prepare, controller, control, skin, register, button, power

with TemporaryDirectory() as temp:
    root = Path(temp)
    source = root / 'Built-in/3.7.3'
    output = root / 'staging'
    dest = output / 'Native Instruments/Maschine Resources/Custom/3.7.3'
    inputs = {controller: 'function C:init()\n'+register+'\nend\n',
              control: button+'\nend\n', skin: power}
    for name, text in inputs.items():
        file = source / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text)
    prepare(source, output, Path(sys.argv[1]))
    for name, text in inputs.items():
        assert (source / name).read_text() == text
        assert 'AlphaPanel' in (dest / name).read_text()
    for path in dest.rglob('*.lua'):
        subprocess.run(['luac', '-p', path], check=True)
    for target in (output, source / 'bad'):
        try:
            prepare(source, target, Path(sys.argv[1]))
        except ValueError:
            continue
        raise AssertionError('unsafe destination accepted')
    (source / skin).write_text('unknown')
    try:
        prepare(source, root / 'other', Path(sys.argv[1]))
    except ValueError:
        assert not (root / 'other').exists()
    else:
        raise AssertionError('unknown layout accepted')
    print('Resource staging and Lua syntax checks passed on synthetic export')
