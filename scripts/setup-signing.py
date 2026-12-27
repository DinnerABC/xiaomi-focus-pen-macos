#!/usr/bin/env python3
"""One-time Mac-local identity for private Xiaomi Pen builds. No trust changes."""
import os
from pathlib import Path
import subprocess
import tempfile

home = Path.home()
directory = home / 'Library/Application Support/Xiaomi Pen'
pin = directory / 'signing.sha1'
name = 'Xiaomi Pen Local org.unixnu.xiaomi-pen-status'
keychain = home / 'Library/Keychains/login.keychain-db'
os.umask(0o077)
directory.mkdir(mode=0o700, parents=True, exist_ok=True)
if pin.exists():
    print('Already configured:', pin)
    raise SystemExit(0)
if not keychain.is_file():
    raise SystemExit('Login keychain unavailable')
found = subprocess.run(['/usr/bin/security','find-certificate','-c',name,str(keychain)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
if found.returncode != 44:
    raise SystemExit('Existing certificate or keychain error. Refusing to rotate.')
with tempfile.TemporaryDirectory(prefix='pen-signing-') as tmp:
    work = Path(tmp)
    (work/'sign.cnf').write_text(f"""[req]
prompt=no
distinguished_name=subject
x509_extensions=usage
[subject]
CN={name}
[usage]
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=critical,codeSigning
""")
    subprocess.run(['/usr/bin/openssl','req','-new','-newkey','rsa:3072','-nodes',
                    '-x509','-sha256','-days','3650','-config','sign.cnf',
                    '-keyout','key.pem','-out','cert.pem'],cwd=tmp,check=True)
    fingerprint = subprocess.check_output(['/usr/bin/openssl','x509','-noout','-fingerprint',
                         '-sha1','-in','cert.pem'],cwd=tmp,text=True).strip().split('=')[-1].replace(':','')
    (work/'identity.pem').write_bytes((work/'cert.pem').read_bytes()+(work/'key.pem').read_bytes())
    subprocess.run(['/usr/bin/security','import','identity.pem','-k',str(keychain),
                    '-f','pemseq','-x','-T','/usr/bin/codesign'],cwd=tmp,check=True)
    with pin.open('x') as output:
        print(fingerprint, file=output)
    print('Pinned local signer', fingerprint)
