"""Host cartridge history keeps complete observations and refuses damaged stores."""
import importlib.util
import tempfile
from pathlib import Path

root = Path(__file__).parents[1]
spec = importlib.util.spec_from_file_location('media_store', root/'fork/brady-test/media_store.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
with tempfile.TemporaryDirectory() as folder:
    target = Path(folder)/'media.json'
    entry = {'model':'M511','y_number':'5153508','cartridge':'','width':1500,'x':206,'height':0,'y':0,'die_cut':False}
    module.record(target, entry)
    module.record(target, entry)
    import json
    assert json.loads(target.read_text()) == [entry]
    for damaged in ['[null]', '[{"broken": true}]']:
        target.write_text(damaged)
        try:
            module.record(target, entry)
            raise AssertionError('damaged list accepted')
        except ValueError:
            assert target.read_text() == damaged
    target.write_text('broken')
    try:
        module.record(target, entry)
        raise AssertionError('damaged store overwritten')
    except json.JSONDecodeError:
        assert target.read_text() == 'broken'
print('Brady media store tests passed')
