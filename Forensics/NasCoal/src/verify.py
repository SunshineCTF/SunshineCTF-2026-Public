"""Verify the player attachment using static extraction only."""
import argparse
import base64
import hashlib
import io
import json
import re
import subprocess
import sys
from xml.etree import ElementTree as ET
from zipfile import ZipFile

import olefile
from build import BASE, REL_NS, CT_NS, VBA_TYPE, extracted_source


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--source', required=True, help='Original macro-free PPTM')
    args = ap.parse_args()
    artifact = BASE / 'attachments' / 'gem_collection.pptm'
    flag = (BASE / 'flag.txt').read_text().strip()
    assert flag == 'sun{yup_issa_gem}'
    assert (BASE / 'description.md').read_text() == 'someone put coal in my gem collection :^(\n'
    source = extracted_source(artifact)
    assert source == (BASE / 'src' / 'MediaCache.bas').read_text().strip()
    encoded_match = re.search(r'encoded = "([A-Za-z0-9+/=]+)"', source)
    assert encoded_match, 'Missing encoded command'
    # Same transformations as CyberChef: From Base64, then Decode text UTF-16LE.
    decoded = base64.b64decode(encoded_match[1], validate=True).decode('utf-16le')
    expected_payload = (
        f"$campaign = '{flag}'\n"
        "$source = 'https://gem-cache.example.invalid/coal.bin'\n"
        "$destination = 'coal.bin'\n"
        "[pscustomobject]@{Operation='download'; Campaign=$campaign; Source=$source; Destination=$destination}\n"
    )
    assert decoded.replace('\r\n', '\n') == expected_payload, 'Unexpected payload behavior'
    # The only executable VBA statements are assignments and Debug.Print.
    stripped = re.sub(r'"(?:[^"]|"")*"', '""', source)
    expected_vba = '''Attribute VB_Name = ""
Option Explicit

Public Sub RefreshCache()
    Dim encoded As String
    Dim commandLine As String
    encoded = ""
    commandLine = "" & encoded
    Debug.Print commandLine
End Sub'''
    assert stripped == expected_vba, 'Unexpected VBA behavior'
    assert flag not in source
    assert flag.encode() not in artifact.read_bytes()
    changed = {'[Content_Types].xml', 'ppt/_rels/presentation.xml.rels'}
    with ZipFile(args.source) as original, ZipFile(artifact) as result:
        assert result.testzip() is None
        assert set(result.namelist()) - set(original.namelist()) == {'ppt/vbaProject.bin'}
        assert set(original.namelist()) <= set(result.namelist())
        for name in original.namelist():
            if name not in changed:
                assert original.read(name) == result.read(name), name
        slides = [n for n in result.namelist() if re.fullmatch(r'ppt/slides/slide\d+\.xml', n)]
        assert len(slides) == 5
        relationships = ET.fromstring(result.read('ppt/_rels/presentation.xml.rels'))
        assert len([r for r in relationships if r.get('Type') == VBA_TYPE and r.get('Target') == 'vbaProject.bin']) == 1
        content_types = ET.fromstring(result.read('[Content_Types].xml'))
        assert any(r.get('PartName') == '/ppt/vbaProject.bin' and r.get('ContentType') == 'application/vnd.ms-office.vbaProject' for r in content_types)
        for name in result.namelist():
            data = result.read(name)
            for encoding in ['ascii', 'utf-16le']:
                assert flag.encode(encoding) not in data, f'Plaintext flag in {name}'
        binary = result.read('ppt/vbaProject.bin')
        assert binary == (BASE / 'src' / 'vbaProject.bin').read_bytes()
    with olefile.OleFileIO(io.BytesIO(binary)) as ole:
        for stream in ole.listdir(streams=True, storages=False):
            data = ole.openstream(stream).read()
            assert flag.encode() not in data
            assert flag.encode('utf-16le') not in data
    manifest = json.loads((BASE / 'build' / 'manifest.json').read_text())
    assert hashlib.sha256(artifact.read_bytes()).hexdigest() == manifest['attachment_sha256']
    from pathlib import Path
    assert hashlib.sha256(Path(args.source).read_bytes()).hexdigest() == manifest['source_sha256']
    qa = BASE / 'build' / 'qa'
    qa.mkdir(exist_ok=True)
    result = subprocess.run([sys.executable, '-W', 'ignore', '-m', 'oletools.olevba', '-c', str(artifact)],
                            capture_output=True, text=True, encoding='utf-8', errors='replace')
    assert result.returncode == 0, result.stderr
    assert 'MediaCache.bas' in result.stdout
    assert encoded_match[1] in result.stdout
    (qa / 'olevba.txt').write_text(result.stdout, encoding='utf-8')
    (qa / 'decoded.txt').write_text(decoded, encoding='utf-8')
    print('PASS: olevba CLI, decoding, flag, inert VBA/payload, no plaintext leak, five unchanged slides, package relationships, hashes')


if __name__ == '__main__':
    main()
