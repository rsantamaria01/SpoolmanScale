"""Privacy gate scans tracked contents, including case variants and binary files."""
import importlib.util
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).parents[1]
spec = importlib.util.spec_from_file_location('conventions', root/'scripts/check_conventions.py')
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as tmp:
    p = Path(tmp)
    subprocess.run(['git','init','-q',tmp],check=True)
    forbidden = bytes([114,97,117,108])
    (p/'note.txt').write_bytes(forbidden.upper())
    (p/'untracked.txt').write_bytes(forbidden)
    subprocess.run(['git','add','note.txt'],cwd=p,check=True)
    assert m.private_name_files(p) == ['note.txt']
    (p/'note.txt').write_text('the maintainer')
    assert m.private_name_files(p) == []
print('Maintainer privacy tests passed')
