#!/usr/bin/env python3
"""Check actual MSI tables and extracted payload; not a Windows install test."""
import csv
import pathlib
import subprocess
import sys


def require(test, message):
    if not test:
        raise SystemExit('MSI verification failed: ' + message)


def read_table(msi, name):
    data = subprocess.check_output(['msiinfo', 'export', str(msi), name], text=True, encoding='utf-8')
    rows = list(csv.reader(data.splitlines(), delimiter='\t'))
    require(len(rows) >= 3, name + ' missing IDT header')
    return [dict(zip(rows[0], row)) for row in rows[3:] if row]


def main():
    msi, stage, version, code = sys.argv[1:]
    msi, stage = pathlib.Path(msi), pathlib.Path(stage)
    props = {row['Property']: row['Value'] for row in read_table(msi, 'Property')}
    require(props.get('ProductName') == 'CursorRift', 'product name')
    require(props.get('Manufacturer') == 'CursorRift', 'manufacturer')
    require(props.get('ProductVersion') == version, 'product version')
    require(props.get('ProductCode', '').strip('{}').lower() == code.lower(), 'product code')
    require(props.get('UpgradeCode', '').strip('{}').lower() == '9a597040-ac2f-4e10-bf5b-3a1c4b3559c7', 'upgrade code')
    require(not props.get('ALLUSERS'), 'must be per-user')
    require(props.get('ARPPRODUCTICON') == 'CursorRift.ico', 'installed apps icon')
    files = read_table(msi, 'File')
    expected = {'CursorRift.exe', 'highrefresh.dll', 'UNLICENSE.txt'}
    require({r['FileName'].split('|')[-1] for r in files} == expected and len(files) == 3, 'exact payload filenames')
    media = read_table(msi, 'Media')
    require(len(media) == 1 and media[0]['Cabinet'].startswith('#'), 'embedded cabinet')
    shortcuts = read_table(msi, 'Shortcut')
    require(len(shortcuts) == 1 and shortcuts[0]['Name'].split('|')[-1] == 'CursorRift'
            and shortcuts[0]['Target'] == '[#CursorRiftExe]'
            and shortcuts[0]['Directory_'] == 'ProgramMenuFolder'
            and shortcuts[0]['WkDir'] == 'INSTALLFOLDER', 'Start menu shortcut')
    dirs = {r['Directory']: r for r in read_table(msi, 'Directory')}
    require(dirs['INSTALLFOLDER']['Directory_Parent'] == 'UserProgramsFolder'
            and dirs['INSTALLFOLDER']['DefaultDir'].split('|')[-1] == 'CursorRift'
            and dirs['UserProgramsFolder']['Directory_Parent'] == 'LocalAppDataFolder', 'installation directory')
    registry = read_table(msi, 'Registry')
    require(len(registry) == 4 and all(r['Root'] == '1' and r['Key'] == r'Software\CursorRift\Installer' for r in registry), 'only intended HKCU registry entries')
    upgrades = read_table(msi, 'Upgrade')
    require(len(upgrades) == 2 and all(r['UpgradeCode'].strip('{}').lower() == '9a597040-ac2f-4e10-bf5b-3a1c4b3559c7' for r in upgrades), 'major upgrade metadata')
    actions = {r['Action'] for r in read_table(msi, 'InstallExecuteSequence')}
    require({'InstallFiles', 'RemoveFiles', 'CreateShortcuts', 'RemoveShortcuts', 'RemoveExistingProducts'} <= actions, 'install/uninstall/upgrade actions')
    extracted = [p for p in (stage / 'extracted').rglob('*') if p.is_file()]
    require(len(extracted) == len(expected) and {p.name for p in extracted} == expected, 'extracted file inventory')
    for p in extracted:
        require(p.read_bytes() == (stage / p.name).read_bytes(), p.name + ' content mismatch')
    print('PASS: MSI product identity, per-user layout, upgrade metadata, shortcut, embedded cabinet and exact payload.')


if __name__ == '__main__':
    main()
