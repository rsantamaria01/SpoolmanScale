"""Source releases retain the build script referenced by their configuration."""
from pathlib import Path
import runpy
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    project = Path(directory)
    (project / 'src').mkdir()
    (project / 'src/app_config.h').write_text('#define FW_VERSION "test"\n')
    (project / 'scripts').mkdir()
    script = (root / 'scripts/brady_component_pin.py').read_bytes()
    (project / 'scripts/brady_component_pin.py').write_bytes(script)
    (project / 'platformio.ini').write_text('[env:test]\nextra_scripts = pre:scripts/brady_component_pin.py\n')
    class Environment:
        def subst(self, key):
            return str(project / 'build') if key == '$BUILD_DIR' else str(project)
        def AddPostAction(self, target, callback):
            callback(None, None, self)
    runpy.run_path(str(root / 'copy_release.py'),
                   init_globals={'env': Environment(), 'Import': lambda _: None})
    copied = project / 'releases/test/source/scripts/brady_component_pin.py'
    assert copied.is_file(), 'Release omits required component pin script'
    assert copied.read_bytes() == script
print('Release build script test passed')
