"""Offline checks for the APN eligibility rules and committed output."""
from pathlib import Path
import re
import runpy
import unittest
from collections import defaultdict
from unittest.mock import patch

root = Path(__file__).resolve().parents[2]
g = runpy.run_path(str(root / 'scripts/generate-apn-directory.py'))


class Filters(unittest.TestCase):
    def test_allowed(self):
        for kind in ('default', 'default,ia,supl', 'default,mms,dun'):
            self.assertEqual('my-apn.example', g['internet'](dict(
                type=kind, apn='My-APN.example', protocol='IPV4V6', authtype='0')))

    def test_rejected(self):
        for key, values in {
            'type': ['', '*', 'ims', 'mms', 'ia,supl', 'default,ims', 'default,emergency'],
            'apn': ['', 'default', 'ims', 'mms.example', 'sos', 'xcap.foo', 'a;b', 'a"b', 'a..b',
                    '-a', 'a-', 'a' * 63, 'a b', 'rac34', 'apn.gprs', 'dun', 'mnc002', 'services', 'data.voip', 'a\r', 'ä', 'test.apn'],
            'user': ['x'], 'password': ['x'], 'authtype': ['1', '2', '3'],
            'server': ['proxy'], 'proxy': ['proxy'], 'port': ['80'], 'network_type_bitmask': ['13'],
            'carrier_enabled': ['false'], 'user_visible': ['false'],
            'protocol': ['IPV6'], 'roaming_protocol': ['IPV6'], 'carrier': ['M2M', 'Test SIM'],
        }.items():
            for value in values:
                record = {'apn': 'internet', 'type': 'default', key: value}
                with self.subTest(key=key, value=value):
                    self.assertIsNone(g['internet'](record))

    def test_conflict(self):
        # Exercise the decision code without downloading source snapshots.
        names = defaultdict(set, {('22201', '33'): {'tim'}})
        ids = defaultdict(set, {'22201': {'33'}, '22250': {'2124'}})
        registry = (defaultdict(set), ids, names, {('22201', '33')})
        gnome = (b'<root><country code="it"><provider><name>Iliad</name><gsm>'
                 b'<network-id mcc="222" mnc="50"/><apn value="iliad"><usage type="internet"/>'
                 b'</apn></gsm></provider></country></root>')
        first = '<apn mcc="222" mnc="01" apn="first" carrier_id="33" type="default"/>'
        for extra, expected in [
            ('', [('', 'first'), ('tim', 'first')]),
            ('apn="other"', []),
            ('apn="first" authtype="1"', []),
            ('apn="other" mvno_type="gid" mvno_match_data="0001"', [('tim', 'first')]),
            ('apn="second" mvno_type="spn" mvno_match_data="Virtual"', [('tim', 'first'), ('virtual', 'second')]),
            ('apn="second" mvno_type="spn" mvno_match_data="TIM"', []),
        ]:
            with self.subTest(extra=extra), patch.dict(g['build'].__globals__, {'registry': lambda _: registry}):
                second = f'<apn mcc="222" mnc="01" type="default" {extra}/>' if extra else ''
                data = ('<apns>' + first + second + '</apns>').encode()
                rows = g['build'](data, b'', gnome)
                self.assertEqual(expected, [(s, a) for key, s, a in rows if key == 122201])

    def decode(self, data):
        # Decode the actual firmware representation independently of render().
        text = data.decode('ascii')
        pool = ''.join(v + '\0' for v in re.findall(r'^    "(.*)\\0"$', text, re.M))
        def read(offset):
            self.assertLess(int(offset), len(pool))
            return pool[int(offset):].split('\0', 1)[0]
        homes = [tuple(map(int, row)) for row in re.findall(r'\{(\d+)u, (\d+), ([01])\}', text)]
        entries = [(read(s), read(a)) for s, a in re.findall(r'\{(\d+), (\d+)\}', text)]
        self.assertEqual(homes[0][1], 0)
        self.assertEqual(homes[-1], (0, len(entries), 0))
        decoded = []
        for (key, first, alias), (_, end, _) in zip(homes, homes[1:]):
            self.assertLess(first, end)
            if alias:
                self.assertTrue(entries[first][0])
                decoded.append((key, '', entries[first][1]))
            decoded.extend((key, s, a) for s, a in entries[first:end])
        return decoded

    def test_groups(self):
        rows = [(122201, '', 'one'), (122201, 'alpha', 'two'), (122201, 'beta', 'one'),
                (122202, '', 'one'), (122202, 'beta', 'one'), (122203, 'alpha', 'one'),
                (122204, '', 'two')]
        self.assertEqual(self.decode(g['render'](rows)), rows)
        with self.assertRaises(ValueError):
            g['render']([(1 << 21, '', 'one')])
        with self.assertRaises(ValueError):
            g['render']([(122201, f'name{i:04}', 'one') for i in range(1024)])

    def test_committed(self):
        data = g['OUT'].read_bytes()
        rows = [(int(key), spn, apn) for key, spn, apn in
                re.findall(r'\{(\d+)u, "([^"]*)", "([^"]+)"\}', data.decode('ascii'))]
        self.assertEqual(len(rows), len({(k, s) for k, s, _ in rows}))
        self.assertEqual(data, g['render'](sorted(rows)))
        self.assertEqual(rows, self.decode(data))
        self.assertEqual(125, len({str(k)[1:4] for k, _, _ in rows}))
        self.assertEqual(420, len({k for k, _, _ in rows}))
        self.assertEqual(844, len(rows))
        for key, spn, apn in rows:
            self.assertTrue(g['valid_home'](str(key)[1:]))
            if spn:
                self.assertEqual(spn, g['token'](spn))
            self.assertEqual(apn, g['internet']({'type': 'default', 'apn': apn}))


if __name__ == '__main__':
    unittest.main()
