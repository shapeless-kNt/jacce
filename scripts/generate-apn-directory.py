#!/usr/bin/env python3
"""Build a conservative offline Internet APN table. See docs/apn-directory.md."""
import argparse
import base64
from collections import defaultdict
import hashlib
from itertools import groupby
from pathlib import Path
import re
import sys
import urllib.request
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'src/modem/ApnDirectoryData.inc'
def reference(name):
    """Use the source URI from the distributed attribution file."""
    notice = (ROOT / 'licenses/ApnDirectory.txt').read_text(encoding='utf-8')
    url, = (line for line in notice.splitlines()
            if line.startswith('https://') and line.endswith('/' + name))
    return url + '?format=TEXT'


SOURCES = {
    'apns-full-conf.xml': (
        reference('apns-full-conf.xml'),
        'fad0e10be3f5373639c1c7fc71e6340f2d81df8f50fe3815ff154554bc2e08b9'),
    'carrier_list.textpb': (
        reference('carrier_list.textpb'),
        '0ba067d061829d70ae3f258f4c62819b0d2fdf86919c7b69db8619c9dbc987e4'),
    'serviceproviders.xml': (
        'https://raw.githubusercontent.com/GNOME/mobile-broadband-provider-info/873ae11bd72214463188ef5d24eccf9f6f18cd66/serviceproviders.xml',
        'b0cc2f6acb63aab7337215db63ab92c21b8b44da77a786e4e53c2ff0bf2cbecd'),
}


def source(name, directory):
    url, expected = SOURCES[name]
    if directory:
        data = (directory / name).read_bytes()
    else:
        with urllib.request.urlopen(url, timeout=60) as response:
            data = response.read(2_000_000)
        if url.endswith('?format=TEXT'):
            data = base64.b64decode(data, validate=True)
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError('Unexpected SHA-256 for ' + name)
    return data


def valid_home(home):
    return re.fullmatch(r'[2-7][0-9]{4,5}', home) is not None


def token(value):
    # Only ASCII case folding and outer space padding, as in ApnDirectory.h.
    if not value.isascii():
        return None
    s = value.strip(' ').lower()
    if 'internal' in s or 'test' in s:
        return None
    return s if re.fullmatch(r"[a-z0-9 &.'()+_/-]{1,32}", s) else None


def registry(data):
    # Parse only the exact, digest-pinned AOSP textpb layout. An identity
    # requiring GID, IMSI or other conditions cannot provide plain aliases.
    text = data.decode('utf-8')
    carriers = re.findall(r'^carrier_id \{\n(.*?)^\}', text, re.S | re.M)
    if len(carriers) != 1597 or text.count('carrier_attribute {') != 1759 or '\\' in text:
        raise ValueError('Review the carrier list format')
    homes, ids, names, plain = defaultdict(set), defaultdict(set), defaultdict(set), set()
    for carrier in carriers:
        cid = re.search(r'  canonical_id: ([0-9]+)\n', carrier)[1]
        brand = re.search(r'  carrier_name: "([^"]*)"\n', carrier)[1]
        for attr in re.findall(r'  carrier_attribute \{\n(.*?)  \}', carrier, re.S):
            spns = re.findall(r'    spn: "([^"]*)"', attr)
            simple = set(re.findall(r'^    (\w+):', attr, re.M)) <= {'mccmnc_tuple', 'spn'}
            for home in re.findall(r'    mccmnc_tuple: "([0-9]+)"', attr):
                if not valid_home(home):
                    continue
                ids[home].add(cid)
                homes[cid].add(home)
                if simple:
                    if not spns or '' in spns:
                        plain.add((home, cid))
                    for s in spns or [brand]:
                        if token(s):
                            names[home, cid].add(token(s))
    return homes, ids, names, plain


def internet(fields):
    """None vetoes a conflicting profile, even if a different one is usable."""
    types = set(fields.get('type', '').split(','))
    if 'default' not in types or types - {'default', 'ia', 'supl', 'mms', 'dun', 'hipri', 'fota', 'xcap', 'cbs'}:
        return None
    if any(fields.get(k) for k in ('user', 'password', 'proxy', 'port', 'server',
                                    'network_type_bitmask', 'profile_id', 'modem_cognitive',
                                    'max_conns', 'max_conns_time')):
        return None
    if fields.get('authtype', '0') != '0' or fields.get('user_visible', 'true') != 'true':
        return None
    if fields.get('carrier_enabled', 'true') != 'true':
        return None
    if any(fields.get(k, 'IP') not in ('IP', 'IPV4V6') for k in ('protocol', 'roaming_protocol')):
        return None
    apn = fields.get('apn', '').lower()
    if apn in {'default', 'none', 'null', 'unknown', 'em'}:
        return None
    if not (1 <= len(apn) <= 62 and all(re.fullmatch(r'[a-z0-9](?:[a-z0-9-]*[a-z0-9])?', p)
                                        for p in apn.split('.'))):
        return None
    if apn.startswith(('rac', 'lac', 'sgsn', 'rnc')) or apn.split('.')[-1] == 'gprs' or apn == 'services':
        return None
    for part in re.split(r'[.-]', apn):
        if part.startswith(('mcc', 'mnc', 'emerg', 'volte', 'vowifi', 'epdg')) or part.endswith('volte'):
            return None
        if part in {'voice', 'voip', 'sms', 'rcs', 'vvm', 'ota', 'entitlement', 'dm', 'provisioning',
                    'service', 'cbs', 'ia', 'dun', 'bip', 'mcx'}:
            return None
    if re.search(r'internal|ims|mms|fota|supl|sos|xcap|admin|emergency|private|test|enterprise|corp|m2m|iot',
                 apn + ' ' + fields.get('carrier', '').lower()):
        return None
    return apn


# Exact home-brand spellings only. No substring matching or MNC substitution.
ITALY = {
    '22207': ('kena mobile',), '22208': ('fastweb',),
    '22236': ('digi',), '22253': ('coopvoce',),
    '22288': ('very', 'very mobile'), '22299': ('very', 'very mobile'),
}


def build(apns, carriers, gnome):
    homes, ids, names, plain = registry(carriers)
    rows, shared, unknown = defaultdict(list), set(), set()
    for element in ET.fromstring(apns).findall('apn'):
        f = element.attrib
        home, cid = f.get('mcc', '') + f.get('mnc', ''), f.get('carrier_id')
        if f.get('mvno_type'):
            shared.add(home)
        kinds = f.get('type', '').split(',')
        if 'default' not in kinds and '*' not in kinds and '' not in kinds:
            continue
        if not home:
            # Never infer a missing PLMN from a carrier ID. Such an entry
            # can still veto a generic default for this carrier.
            unknown.add(cid)
            shared.update(homes[cid])
            continue
        if valid_home(home) and len(f['mcc']) == 3:
            rows[home].append(f)

    candidates = defaultdict(set)
    for home, profiles in rows.items():
        generic = [f for f in profiles if not f.get('mvno_type')]
        for f in profiles:
            if f.get('mvno_type') == 'spn':
                spn = token(f.get('mvno_match_data', ''))
                if spn:
                    candidates[home, spn].add(internet(f))
        if not generic:
            continue
        # Reject ambiguous defaults before dropping entries requiring auth.
        options = {internet(f) for f in generic}
        claimed = {f.get('carrier_id') for f in generic if f.get('carrier_id')}
        if len(options) != 1 or None in options or len(claimed) > 1 or (claimed or ids[home]) & unknown:
            continue
        value = options.pop()
        if (len(ids[home]) == 1 and home not in shared and (not claimed or claimed == ids[home])
                and (home, next(iter(ids[home]))) in plain):
            candidates[home, ''].add(value)
        for cid in claimed or (ids[home] if len(ids[home]) == 1 else set()):
            for name in names[home, cid]:
                candidates[home, name].add(value)
        for name in ITALY.get(home, ()):
            candidates[home, name].add(value)

    # AOSP Iliad Italy is GID-qualified. Use the independent GNOME internet
    # record, never generalize AOSP's GID selector or reuse the French PLMN.
    it = ET.fromstring(gnome).find("country[@code='it']")
    records = [(p.findtext('name'), a.get('value')) for p in it.findall('provider')
               for g in p.findall('gsm') if g.find("network-id[@mcc='222'][@mnc='50']") is not None
               for a in g.findall('apn') if a.find("usage[@type='internet']") is not None
               and not any(a.find(x) is not None for x in ('username', 'password', 'proxy', 'authentication'))]
    if records != [('Iliad', 'iliad')] or ids['22250'] != {'2124'}:
        raise ValueError('Review the Iliad Italy internet profile')
    for spn in ('', 'iliad'):
        candidates['22250', spn].add('iliad')
    return sorted((int('1' + home), spn, next(iter(values))) for (home, spn), values in candidates.items()
                  if len(values) == 1 and None not in values)


def render(rows):
    header = ('// Generated by scripts/generate-apn-directory.py. Do not edit.\n'
              '// Adapted APN data. Copyright and sources in licenses/ApnDirectory.txt.\n'
              '// SPDX-License-Identifier: Apache-2.0\n'
              '// Includes public-domain GNOME data. See licenses/ApnDirectory.txt.\n')
    # Longest first so suffixes can share a terminator. Keep the records in
    # comments for human review and offline regeneration by the unit test.
    pool = ''
    offsets = {}
    lines = [header, 'inline constexpr char strings[] =\n']
    for text in sorted({s for _, spn, apn in rows for s in (spn, apn)}, key=lambda s: (-len(s), s)):
        offset = pool.find(text + '\0')
        if offset < 0:
            offset = len(pool)
            pool += text + '\0'
            lines.append(f'    "{text}\\0"\n')
        offsets[text] = offset
    if len(pool) > 65536:
        raise ValueError('APN string pool exceeds 16-bit offsets')
    if rows != sorted(rows) or len({(k, s) for k, s, _ in rows}) != len(rows):
        raise ValueError('APN keys must be sorted and unique')
    lines.append(';\ninline constexpr Home homes[] = {\n')
    entries = []
    first = 0
    for key, records in groupby(rows, key=lambda row: row[0]):
        if not 0 < key < 1 << 21:
            raise ValueError('APN key exceeds 21 bits')
        group = list(records)
        # An explicit empty-SPN profile may share the first named APN. Never
        # infer one from a brand, or merge distinct APNs on the same network.
        alias = len(group) > 1 and not group[0][1] and group[0][2] == group[1][2]
        lines.append(f'    {{{key}u, {first}, {int(alias)}}},\n')
        for i, (_, spn, apn) in enumerate(group):
            comment = f'// {{{key}u, "{spn}", "{apn}"}}\n'
            if not i and alias:
                entries.append('    ' + comment)
            else:
                entries.append(f'    {{{offsets[spn]}, {offsets[apn]}}}, ' + comment)
                first += 1
    if first >= 1 << 10:
        raise ValueError('APN group boundary exceeds 10 bits')
    lines.append(f'    {{0u, {first}, 0}}, // end of directory\n}};\ninline constexpr Entry directory[] = {{\n')
    return (''.join(lines + entries) + '};\n').encode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sources', type=Path, help='local directory of decoded source files')
    parser.add_argument('--check', action='store_true', help='verify the committed include without modifying it')
    args = parser.parse_args()
    rows = build(*(source(name, args.sources) for name in SOURCES))
    homes = {str(key)[1:] for key, _, _ in rows}
    print('rows', len(rows), 'PLMNs', len(homes), 'MCCs', len({h[:3] for h in homes}),
          'PLMN only', sum(not spn for _, spn, _ in rows),
          'Italy', sum(h.startswith('222') for h in homes))
    data = render(rows)
    if args.check:
        if data != OUT.read_bytes():
            sys.exit('APN directory differs')
    else:
        OUT.write_bytes(data)


if __name__ == '__main__':
    main()
