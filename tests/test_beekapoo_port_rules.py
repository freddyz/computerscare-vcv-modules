import copy
import importlib.util
import json
from pathlib import Path
import unittest
import tempfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('port_rules', ROOT / 'scripts/generate-beekapoo-port-rules.py')
rules = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rules)


class PortRulesTest(unittest.TestCase):
    def setUp(self):
        self.data = json.loads((rules.SOURCE / 'Fundamental.json').read_text())

    def test_all_bundled_rules_and_reproducible_output(self):
        rules.validate(self.data)
        self.assertEqual(rules.generate(), rules.TARGET.read_text())

    def test_preferred_mix_and_readable_labels(self):
        mixer = self.data['modules']['VCMixer']
        self.assertEqual(mixer['preferredOutputs'], [0])
        self.assertEqual(mixer['outputs']['0']['label'], 'MIX')
        self.assertEqual(mixer['inputs']['6']['requiresOutputs'], [[0, 2]])
        self.assertEqual(mixer['inputs']['6']['requiresInputs'], [[2]])

    def test_source_preferences_and_mixer_requirements(self):
        self.assertEqual(self.data['modules']['VCMixer']['outputs']['0']['requiresInputs'], [[1], [2]])
        for slug in ('Logic', 'Compare'):
            self.assertEqual(self.data['modules'][slug]['preferDifferentSources'], [[0, 1]])
        for value in ([[0]], [[]], [[0, 99]], [[0, 0]], [[True, 1]], [0], None):
            data = copy.deepcopy(self.data)
            data['modules']['Logic']['preferDifferentSources'] = value
            with self.assertRaises(ValueError): rules.validate(data)
        self.data['modules']['Logic']['preferDifferentSources'] = []
        rules.validate(self.data)

    def test_labels_do_not_affect_compiled_rules(self):
        original = rules.generate()
        source = rules.SOURCE
        with tempfile.TemporaryDirectory() as folder:
            try:
                rules.SOURCE = Path(folder)
                for path in source.glob('*.json'):
                    data = json.loads(path.read_text())
                    for module in data['modules'].values():
                        for side in ('inputs', 'outputs'):
                            for port in module.get(side, {}).values():
                                port.pop('label', None)
                    (rules.SOURCE / path.name).write_text(json.dumps(data))
                self.assertEqual(original, rules.generate())
            finally:
                rules.SOURCE = source

    def test_unknown_ids_empty_groups_and_type_fields_rejected(self):
        for value in ([[99]], [[]], [1], [[True]], [[0, 0]]):
            data = copy.deepcopy(self.data)
            data['modules']['VCO']['inputs']['3']['requiresOutputs'] = value
            with self.assertRaises(ValueError): rules.validate(data)
        self.data['modules']['VCO']['outputs']['0']['signal'] = 'sound'
        with self.assertRaises(ValueError): rules.validate(self.data)

    def test_multiple_and_or_groups(self):
        self.data['modules']['Delay']['outputs']['0']['requiresInputs'] = [[4], [0, 1]]
        rules.validate(self.data)

    def test_circular_dependencies_rejected(self):
        self.data['modules']['VCO']['inputs']['0']['requiresInputs'] = [[1]]
        self.data['modules']['VCO']['inputs']['1']['requiresInputs'] = [[0]]
        with self.assertRaises(ValueError): rules.validate(self.data)

    def test_unknown_preferred_output(self):
        self.data['modules']['VCMixer']['preferredOutputs'] = [50]
        with self.assertRaises(ValueError): rules.validate(self.data)

    def test_parameter_recipes_and_rejections(self):
        self.assertNotIn('Split', self.data['modules'])
        self.assertEqual(len(self.data['modules']['Pulses']['parameters']), 10)
        self.assertNotIn('initial', self.data['modules']['Pulses']['parameters']['0'])
        for value in ({'ranges': [[1, -1]]}, {'choices': []}, {'value': True},
                      {'value': 1, 'choices': [0]}, {'ranges': [[0, float('inf')]]},
                      {'value': 0, 'requiresInputs': [[99]]}):
            data=copy.deepcopy(self.data)
            data['modules']['VCO']['parameters']['2']['initial']=value
            with self.assertRaises(ValueError): rules.validate(data)
        for value in ({'choices': [-12,0,12]}, {'ranges': [[-1,-.6],[.6,1]]},
                      {'value': .75, 'requiresInputs': [[1]]}):
            data=copy.deepcopy(self.data)
            data['modules']['VCO']['parameters']['2']['initial']=value
            rules.validate(data)

    def test_ordered_channels_and_scale_masks(self):
        self.assertNotIn('VCA',self.data['modules'])
        self.assertEqual(self.data['modules']['Quantizer']['initialMasks']['enabledNotes'], {'size':12,'enabled':[3,9]})
        for change in ('overlap','shape','unknown','mask','button'):
            data=copy.deepcopy(self.data)
            m=data['modules']['8vert']
            if change=='overlap':m['channels'][1]['inputs']=[0]
            if change=='shape':m['channels'][1]['outputs']=[]
            if change=='unknown':m['channels'][1]['inputs']=[100]
            if change=='mask':data['modules']['Quantizer']['initialMasks']['enabledNotes']['enabled']=[1,13]
            if change=='button':data['modules']['Pulses']['outputs']['0']['exposeParameters']=[99]
            with self.assertRaises(ValueError):rules.validate(data)

    def test_generation_preferences(self):
        self.assertTrue(all(o['exposeWeight'] == 0 for o in self.data['modules']['Noise']['outputs'].values()))
        self.assertGreater(self.data['modules']['ADSR']['outputs']['0']['modulationWeight'], 1)
        for side, key in [('inputs', 'feedbackWeight'), ('outputs', 'exposeWeight'), ('outputs', 'modulationWeight')]:
            for value in (-1, 1001, True, 1.5, '2', None):
                data = copy.deepcopy(self.data)
                data['modules']['VCO'][side]['0'][key] = value
                with self.assertRaises(ValueError): rules.validate(data)
            for value in (0, 1, 1000):
                data = copy.deepcopy(self.data)
                data['modules']['VCO'][side]['0'][key] = value
                rules.validate(data)

    def test_bad_version_and_unknown_fields(self):
        self.data['version'] = 99
        with self.assertRaises(ValueError): rules.validate(self.data)


if __name__ == '__main__': unittest.main()
