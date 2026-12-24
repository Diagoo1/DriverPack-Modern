"""Check the fingerprints of the bundled fonts before a build."""
from pathlib import Path
import hashlib, json
def main():
    folder=Path(__file__).resolve().parents[2]/'assets/fonts'
    for name,digest in json.loads((folder/'PROVENANCE.json').read_text('utf-8'))['files'].items():
        path=folder/name
        if not path.exists() or hashlib.sha256(path.read_bytes()).hexdigest()!=digest:raise RuntimeError('Missing or modified bundled font asset: '+name)
    print('Font fingerprints verified.')
if __name__=='__main__':main()
