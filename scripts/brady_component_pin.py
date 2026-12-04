"""Constrain the project-local component used by pioarduino's core rebuild."""
from pathlib import Path
import shutil

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
component = project / ".dummy"
source = Path(env.PioPlatform().get_dir()) / "builder" / "build_lib"
if not component.exists():
    shutil.copytree(source, component)
manifest = component / "idf_component.yml"
text = manifest.read_text()
pin = '  espressif/esp-dl: "==3.3.13"\n'
if pin not in text:
    # esp-sr 2.5.5 needs compile_register.cmake, removed in esp-dl 3.3.16.
    text = text.replace("dependencies:\n", "dependencies:\n" + pin, 1)
    manifest.write_text(text)
