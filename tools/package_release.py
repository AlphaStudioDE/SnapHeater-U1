"""Package reviewed app-only firmware and Android testing APK; no device access.

Only the explicit allowlist below is exported. No sdkconfig, full-flash dump,
private work directory, signing key or build log is copied.
"""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package_links(text, folder, names):
    def replace(match):
        label, link = match.groups()
        if ':' in link or link.startswith('#'):
            return match.group(0)
        # Resolve repository-relative documentation without leaking local paths.
        target = (ROOT / folder / link.split('#')[0]).resolve().relative_to(ROOT)
        anchor = '#' + link.split('#', 1)[1] if '#' in link else ''
        local = names.get(target.as_posix())
        if local:
            return f'[{label}]({local}{anchor})'
        return f'{label} (source tree · {target.as_posix()})'
    return re.sub(r'\[([^\]]+)\]\(([^)]+)\)', replace, text)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--apk', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--aapt', type=Path, required=True)
    parser.add_argument('--prerelease', action='store_true', help='Label a reviewed public testing package')
    args = parser.parse_args()
    version = re.search(r'#define SHU1_FW_VERSION\s+"([^"]+)"', (ROOT/'main/app_config.h').read_text()).group(1)
    assert version == '1.0.2', 'Review package naming/policy for each release'
    if not __debug__:
        raise RuntimeError('Run without -O so release checks stay enabled')
    head = subprocess.check_output(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'], text=True).strip()
    assert not subprocess.check_output(['git', '-C', str(ROOT), 'status', '--porcelain']), 'Dirty source tree'
    image = args.build/'SnapHeater_U1.bin'
    raw = image.read_bytes()
    assert 288 < len(raw) <= 0x1e0000 and raw[0] == 0xE9
    assert int.from_bytes(raw[12:14], 'little') == 5, 'Expected ESP32-C3'
    assert raw[23] == 1 and hashlib.sha256(raw[:-32]).digest() == raw[-32:], 'Invalid image digest'
    assert raw[176:208].hex() == digest(args.build/'SnapHeater_U1.elf'), 'ELF and BIN differ'
    assert raw[32:36] == bytes.fromhex('3254cdab'), 'ESP app descriptor missing'
    assert raw[48:80].split(b'\0')[0].decode() == version, 'Stale embedded version'
    assert raw[80:112].split(b'\0')[0] == b'SnapHeater_U1'
    provenance = json.loads((args.build/'build-manifest.json').read_text())
    assert provenance['firmware_version'] == version and provenance['git_revision'] == head
    assert provenance['dependencies_lock_sha256'] == digest(ROOT/'dependencies.lock')
    config = json.loads((args.build/'project_description.json').read_text(encoding='utf-8'))['config_file']
    assert provenance['sdkconfig_sha256'] == digest(Path(config))
    header = (args.build/'config/sdkconfig.h').read_text(encoding='utf-8')
    expected = {
        'IDF_TARGET': '"esp32c3"', 'PARTITION_TABLE_CUSTOM_FILENAME': '"partitions.csv"',
        'SHU1_ENABLE_FAN_TRIAC_CONTROL': '1', 'SHU1_ENABLE_HEATER_OUTPUT': '1',
        'SHU1_ENABLE_PHYSICAL_CONTROLS': '1', 'SHU1_MAX_TARGET_TEMP_C': '55',
        'BOOTLOADER_APP_ROLLBACK_ENABLE': '1', 'ESP_TASK_WDT_PANIC': '1',
        'SHU1_BLE_MAX_READ_BYTES': '6144', 'SHU1_BLE_MAX_WRITE_BYTES': '1024',
    }
    for key, value in expected.items():
        assert f'#define CONFIG_{key} {value}' in header.splitlines(), f'Unexpected build option {key}'
    assert '#define CONFIG_SHU1_ENABLE_GPIO_PROBE 1' not in header
    assert provenance['artifacts']['partition-table.bin']['sha256'] == digest(args.build/'partition_table/partition-table.bin')
    assert not provenance['source_dirty'], 'Commit reviewed sources before packaging'
    assert provenance['artifacts']['SnapHeater_U1.bin']['sha256'] == digest(image)
    assert provenance['artifacts']['app-debug.apk']['sha256'] == digest(args.apk)
    badging = subprocess.check_output([str(args.aapt), 'dump', 'badging', str(args.apk)], encoding='utf-8', errors='replace')
    assert "package: name='com.alphastudio.snapheateru1'" in badging
    config_path = 'generated/source/buildConfig/debug/com/alphastudio/snapheateru1/BuildConfig.java'
    assert 'ENABLE_VISUAL_PREVIEW = false;' in (args.apk.parents[3]/config_path).read_text(encoding='utf-8')
    assert "versionName='1.0.2'" in badging and "versionCode='9'" in badging, 'Never package a local preview APK'
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)  # Never overwrite an existing release.
    bin_name = f'SnapHeater-U1-{version}-ota.bin'
    apk_name = f'SnapHeater-U1-Android-{version}-debug.apk'
    shutil.copyfile(image, out/bin_name)
    shutil.copyfile(args.apk, out/apk_name)
    documents = {
        'INSTALL.md': 'docs/INSTALL_1.0.2.md',
        'UPDATE-PL.md': 'docs/UPDATE_1.0.2_PL.md',
        'TESTING-RISK-NOTICE.md': 'docs/HARDWARE_LIABILITY_DISCLAIMER.md',
        'SAFETY-STATUS.md': 'docs/SAFETY_STATUS.md',
        'RELEASE-NOTES.md': 'docs/RELEASE_1.0.2.md',
        'SENSOR-IDENTITY-EXPERIMENT.md': 'docs/SENSOR_IDENTITY_EXPERIMENT.md',
        'FluidU1.md': 'docs/FLUID.md',
        'CONTROL.md': 'docs/APP_CONTROL_CONTRACT.md',
        'FAN.md': 'docs/panda_breath_fan_triac.md',
        'LICENSE.txt': 'LICENSE',
        'THIRD-PARTY-NOTICES.md': 'THIRD_PARTY_NOTICES.md',
        'DragonBreath-MIT.txt': 'docs/licenses/DragonBreath-MIT.txt',
        'dragon-core-MIT.txt': 'docs/licenses/dragon-core-MIT.txt',
    }
    names = {path: name for name, path in documents.items()}
    for name, source in documents.items():
        text = (ROOT/source).read_text(encoding='utf-8')
        (out/name).write_text(package_links(text, Path(source).parent, names), encoding='utf-8')
    provenance.update({
        'status': 'testing-prerelease' if args.prerelease else 'local-candidate',
        'app_elf_sha256': raw[176:208].hex(),
        'android_version': version, 'android_version_code': 9,
        'visual_preview_available': False,
        'android_build_type': 'debug/testing; not production-signed',
        'installation': 'app-only OTA; never flash application at 0x0',
        'artifact_files': {p.name: {'sha256': digest(p), 'bytes': p.stat().st_size}
                           for p in out.iterdir() if p.is_file()},
    })
    (out/'manifest.json').write_text(json.dumps(provenance, indent=2)+'\n', encoding='utf-8')
    # Internal checksums cover the package payload, not the ZIP itself.
    files = sorted(out.iterdir())
    sums = ''.join(f'{digest(p)}  {p.name}\n' for p in files)
    archive = out/f'SnapHeater-U1-{version}-tester.zip'
    with ZipFile(archive, 'w', ZIP_DEFLATED) as zipfile:
        for path in files:
            zipfile.write(path, path.name)
        zipfile.writestr('SHA256SUMS.txt', sums)
    (out/'SHA256SUMS.txt').write_text(sums+f'{digest(archive)}  {archive.name}\n', encoding='utf-8')
    with ZipFile(archive) as zipfile:
        assert zipfile.testzip() is None
        assert sorted(zipfile.namelist()) == sorted([p.name for p in files] + ['SHA256SUMS.txt'])
        assert zipfile.read('SHA256SUMS.txt').decode() == sums
        for path in files:
            assert hashlib.sha256(zipfile.read(path.name)).hexdigest() == digest(path)
    print(json.dumps({'directory': str(out), 'files': [p.name for p in out.iterdir()]}, indent=2))


if __name__ == '__main__':
    main()
