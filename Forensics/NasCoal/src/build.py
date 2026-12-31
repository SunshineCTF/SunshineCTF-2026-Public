"""Add the native VBA project without rewriting slide or media parts."""
import argparse
import hashlib
import json
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from oletools.olevba import VBA_Parser

BASE = Path(__file__).resolve().parents[1]
REL_NS = 'http://schemas.openxmlformats.org/package/2006/relationships'
CT_NS = 'http://schemas.openxmlformats.org/package/2006/content-types'
VBA_TYPE = 'http://schemas.microsoft.com/office/2006/relationships/vbaProject'


def extracted_source(path, data=None):
    parser = VBA_Parser(str(path), data=data)
    try:
        modules = list(parser.extract_macros())
    finally:
        parser.close()
    if len(modules) != 1 or modules[0][2] != 'MediaCache.bas':
        raise ValueError('Expected exactly one MediaCache module')
    source = modules[0][3]
    if isinstance(source, bytes):
        source = source.decode('cp1252')
    return source.replace('\r\n', '\n').strip()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--source', required=True, type=Path, help='Original macro-free PPTM')
    ap.add_argument('--donor', type=Path, help='PPTM saved after importing and compiling MediaCache.bas')
    args = ap.parse_args()
    out = BASE / 'attachments' / 'gem_collection.pptm'
    if args.source.resolve() == out.resolve():
        raise ValueError('Source must not be the output file')
    with ZipFile(args.source) as source:
        if 'ppt/vbaProject.bin' in source.namelist():
            raise ValueError('Source already contains VBA')
        parts = [(entry, source.read(entry.filename)) for entry in source.infolist()]
    native = BASE / 'src' / 'vbaProject.bin'
    if args.donor:
        with ZipFile(args.donor) as donor:
            vba = donor.read('ppt/vbaProject.bin')
    else:
        vba = native.read_bytes()
    expected = (BASE / 'src' / 'MediaCache.bas').read_text().strip()
    if extracted_source('vbaProject.bin', vba) != expected:
        raise ValueError('Native VBA differs from MediaCache.bas; import, compile, and save it again')
    out.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(out, 'w') as result:
        for entry, data in parts:
            if entry.filename == '[Content_Types].xml':
                root = ET.fromstring(data)
                ET.SubElement(root, '{%s}Override' % CT_NS, {
                    'PartName': '/ppt/vbaProject.bin',
                    'ContentType': 'application/vnd.ms-office.vbaProject',
                })
                data = ET.tostring(root, encoding='utf-8', xml_declaration=True)
            elif entry.filename == 'ppt/_rels/presentation.xml.rels':
                root = ET.fromstring(data)
                ids = {r.get('Id') for r in root}
                index = 1
                while f'rId{index}' in ids:
                    index += 1
                ET.SubElement(root, '{%s}Relationship' % REL_NS, {
                    'Id': f'rId{index}', 'Type': VBA_TYPE, 'Target': 'vbaProject.bin',
                })
                data = ET.tostring(root, encoding='utf-8', xml_declaration=True)
            result.writestr(entry, data)
        entry = ZipInfo('ppt/vbaProject.bin', date_time=(2026, 9, 19, 0, 0, 0))
        entry.compress_type = ZIP_DEFLATED
        result.writestr(entry, vba)
    if args.donor:
        native.write_bytes(vba)
    manifest = {
        'source_sha256': hashlib.sha256(args.source.read_bytes()).hexdigest(),
        'attachment_sha256': hashlib.sha256(out.read_bytes()).hexdigest(),
        'vba_sha256': hashlib.sha256(vba).hexdigest(),
        'attachment_bytes': out.stat().st_size,
    }
    (BASE / 'build').mkdir(exist_ok=True)
    (BASE / 'build' / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(out)


if __name__ == '__main__':
    main()
