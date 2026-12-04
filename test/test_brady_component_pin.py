"""The project pin is repeatable and does not edit the platform template."""
from pathlib import Path
import runpy
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    base = Path(directory)
    project = base / 'project'
    project.mkdir()
    platform = base / 'platform'
    template = platform / 'builder/build_lib'
    template.mkdir(parents=True)
    original = 'dependencies:\n  idf: ">=5.1"\n'
    (template / 'idf_component.yml').write_text(original)
    class Platform:
        def get_dir(self):
            return str(platform)
    class Environment:
        def subst(self, value):
            assert value == '$PROJECT_DIR'
            return str(project)
        def PioPlatform(self):
            return Platform()
    for _ in range(2):
        runpy.run_path(str(root / 'scripts/brady_component_pin.py'),
                       init_globals={'env': Environment(), 'Import': lambda _: None})
    text = (project / '.dummy/idf_component.yml').read_text()
    assert text.count('espressif/esp-dl: "==3.3.13"') == 1
    assert 'idf: ">=5.1"' in text
    assert (template / 'idf_component.yml').read_text() == original
print('Project-local component pin tests passed')
