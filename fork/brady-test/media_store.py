"""Import stable MEDIA JSON lines from a bench log into a local cartridge history."""
import json
import os
from pathlib import Path
import tempfile


def validate(entry):
    if not isinstance(entry, dict):
        raise ValueError('Invalid media record')
    required = {'model', 'y_number', 'cartridge', 'width', 'x', 'height', 'y', 'die_cut'}
    if set(entry) != required or entry['model'] != 'M511':
        raise ValueError('Invalid media observation')
    if any(type(entry[key]) is not int or not 0 <= entry[key] <= 9999
           for key in ('width', 'x', 'height', 'y')) or not entry['width']:
        raise ValueError('Invalid media dimensions')
    if type(entry['die_cut']) is not bool or any(not isinstance(entry[k], str) for k in ('y_number', 'cartridge')):
        raise ValueError('Invalid media identity')
    if not entry['y_number'] or len(entry['y_number']) > 32 or len(entry['cartridge']) > 64:
        raise ValueError('Invalid identity length')
    dots = {k: (entry[k]*300+500)//1000 for k in ('width','x','height','y')}
    if not 0 < dots['width'] <= 450 or dots['width']+dots['x'] > 512 or dots['height']+dots['y'] > 7310:
        raise ValueError('Media outside supported geometry')
    if entry['die_cut'] != (entry['height'] > 0) or (entry['die_cut'] and not dots['height']):
        raise ValueError('Inconsistent media length')


def record(path, entry):
    path = Path(path)
    validate(entry)
    entries = json.loads(path.read_text()) if path.exists() else []
    if not isinstance(entries, list):
        raise ValueError('Invalid history; refusing overwrite')
    for existing in entries:
        validate(existing)
    if entry in entries:
        return
    entries.append(entry)
    with tempfile.NamedTemporaryFile('w', dir=path.parent, delete=False) as out:
        json.dump(entries, out, indent=2)
        out.write('\n')
        name = out.name
    os.replace(name, path)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('store', type=Path)
    args = parser.parse_args()
    for line in args.log.read_text().splitlines():
        if line.startswith('MEDIA JSON '):
            record(args.store, json.loads(line[len('MEDIA JSON '):]))
