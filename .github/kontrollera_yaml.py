"""Kontrollerar att alla YAML-filer går att läsa och att ingen nyckel finns två gånger."""
import pathlib
import sys

import yaml


class Laddare(yaml.SafeLoader):
    """Klarar ESPHomes och Home Assistants egna taggar, till exempel !include, !secret och !lambda."""


def egen_tagg(laddare, suffix, nod):
    if isinstance(nod, yaml.ScalarNode):
        return laddare.construct_scalar(nod)
    if isinstance(nod, yaml.SequenceNode):
        return laddare.construct_sequence(nod, deep=True)
    return objekt(laddare, nod)


def objekt(laddare, nod):
    sedda = set()
    for nyckel, _ in nod.value:
        k = laddare.construct_object(nyckel, deep=True)
        if k in sedda:
            raise yaml.constructor.ConstructorError(None, None, f'nyckeln "{k}" finns två gånger', nyckel.start_mark)
        sedda.add(k)
    return yaml.SafeLoader.construct_mapping(laddare, nod, deep=True)


Laddare.add_multi_constructor('!', egen_tagg)
Laddare.add_constructor(yaml.resolver.BaseResolver.DEFAULT_MAPPING_TAG, objekt)

rot = pathlib.Path(__file__).parents[1]
filer = sorted(f for m in ('*.yaml', '*.yml', '*.yaml.exempel') for f in rot.rglob(m) if '.esphome' not in f.parts)
fel = 0
for f in filer:
    try:
        assert yaml.load(f.read_text(encoding='utf8'), Laddare), 'filen är tom'
    except (yaml.YAMLError, AssertionError) as e:
        fel += 1
        print(f'::error file={f.relative_to(rot)}::{str(e).replace(chr(10), " ")}')
print(f'{len(filer)} filer, {fel} fel')
sys.exit(bool(fel) or not filer)
