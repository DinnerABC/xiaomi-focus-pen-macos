#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Standalone builder and optional user-level installer for Xiaomi Pen.app.

This app is optional userspace companion software for UniXNU-sheng's pure-kernel
Focus Pen driver (`touch-pen=1`). It does not build or install any root daemon.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
APP_NAME = 'Xiaomi Pen.app'
BUNDLE_ID = 'org.unixnu.xiaomi-pen-status'
APPEX_BUNDLE_ID = 'org.unixnu.xiaomi-pen-status.live-activity'
AGENT_PLIST = Path.home() / 'Library/LaunchAgents' / f'{BUNDLE_ID}.plist'


def run(*args, env=None):
    subprocess.run([str(arg) for arg in args], check=True, env=env)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def parse_version(text):
    parts = [int(p) for p in re.findall(r'\d+', text or '')]
    return tuple(parts[:2]) if len(parts) >= 2 else (parts[0], 0) if parts else (0, 0)


def probe_sdk(developer_dir=None):
    env = os.environ.copy()
    if developer_dir:
        env['DEVELOPER_DIR'] = str(developer_dir)
    try:
        sdk_path = subprocess.check_output(
            ['xcrun', '--sdk', 'macosx', '--show-sdk-path'], text=True, env=env, stderr=subprocess.DEVNULL
        ).strip()
        sdk_ver = subprocess.check_output(
            ['xcrun', '--sdk', 'macosx', '--show-sdk-version'], text=True, env=env, stderr=subprocess.DEVNULL
        ).strip()
        return dict(developer_dir=str(developer_dir) if developer_dir else env.get('DEVELOPER_DIR'),
                    sdk_path=sdk_path, sdk_version=sdk_ver, version_tuple=parse_version(sdk_ver), env=env)
    except (subprocess.CalledProcessError, FileNotFoundError):
        return None


def detect_live_activity_sdk(explicit_dir=None, mode='auto'):
    if mode == 'off':
        return None
    candidates = []
    if explicit_dir:
        candidates.append(explicit_dir)
    if os.environ.get('SHENG_PEN_SDK_DEVELOPER_DIR'):
        candidates.append(os.environ['SHENG_PEN_SDK_DEVELOPER_DIR'])
    candidates.append(None)
    apps = Path('/Applications')
    if apps.is_dir():
        for app_bundle in sorted(apps.glob('Xcode*.app'), reverse=True):
            candidates.append(str(app_bundle / 'Contents/Developer'))
    seen = set()
    for candidate in candidates:
        key = candidate or '<default>'
        if key in seen:
            continue
        seen.add(key)
        if candidate and not Path(candidate).is_dir():
            continue
        info = probe_sdk(candidate)
        if info and info['version_tuple'] >= (27, 3):
            return info
    if mode == 'on':
        raise SystemExit('error: --live-activity=on requested, but no macOS 27.3+ SDK was found')
    return None


SIGNING_PIN = Path.home() / 'Library/Application Support/Xiaomi Pen/signing.sha1'


def resolve_signer(value):
    if value is not None:
        return value
    if not SIGNING_PIN.is_file():
        raise SystemExit('Run scripts/setup-signing.py once or use --sign - for a disposable test.')
    fingerprint = SIGNING_PIN.read_text().strip()
    if not re.fullmatch(r'[0-9A-F]{40}', fingerprint):
        raise SystemExit('Invalid Xiaomi Pen signing pin. Refusing ad-hoc fallback.')
    return fingerprint


def requirement(app):
    output = subprocess.check_output(['codesign','-d','-r-',str(app)],
                                     stderr=subprocess.STDOUT, text=True)
    return next(line.split('=>',1)[1].strip() for line in output.splitlines() if 'designated =>' in line)


def check_update(old, new):
    for app in (old, new):
        run('codesign','--verify','--strict','--deep',app)
    for source, target in ((old,new),(new,old)):
        run('codesign','--verify','--strict','-R=' + requirement(source),target)


def build_app(out: Path, target: str, live_activity_mode: str, sdk_developer_dir: str | None, sign_identity: str):
    if (out / 'manifest.json').is_symlink() or (out / APP_NAME).is_symlink():
        raise SystemExit('Refusing symlinked output files.')
    if (out / APP_NAME).exists() or (out / 'manifest.json').exists():
        try:
            previous = json.loads((out / 'manifest.json').read_text())
            executable = out / APP_NAME / 'Contents/MacOS/xiaomi-pen-status'
            if previous.get('app_executable_sha256') != sha(executable):
                raise ValueError('previous executable changed')
        except (OSError, ValueError, AttributeError) as error:
            raise SystemExit(f'Use a separate --out directory. Unrecognized output: {error}')
        shutil.rmtree(out / APP_NAME)
    out.mkdir(parents=True, exist_ok=True)

    app = out / APP_NAME
    resources = app / 'Contents/Resources'
    app_bin = app / 'Contents/MacOS'
    resources.mkdir(parents=True, exist_ok=True)
    app_bin.mkdir(parents=True, exist_ok=True)

    common = ('xcrun', '--sdk', 'macosx', 'clang', '-target', target, '-O2', '-Wall', '-Wextra', '-Werror')
    executable = app_bin / 'xiaomi-pen-status'
    la_sdk = detect_live_activity_sdk(sdk_developer_dir, live_activity_mode)
    live_activity_enabled = la_sdk is not None
    appex = None

    if live_activity_enabled:
        la_env = la_sdk['env']
        la_dir = ROOT / 'src/liveactivity'
        with tempfile.TemporaryDirectory(prefix='xiaomi-pen-la-') as tmp:
            tmp_path = Path(tmp)
            app_obj = tmp_path / 'xiaomi-pen-status.o'
            bridge_obj = tmp_path / 'PenLiveActivityBridge.o'
            run('xcrun', '--sdk', 'macosx', 'clang', '-target', target, '-O2',
                '-Wall', '-Wextra', '-Werror', '-fobjc-arc', '-DSHENG_PEN_LIVE_ACTIVITY=1',
                '-c', ROOT / 'src/xiaomi-pen-status.m', '-o', app_obj, env=la_env)
            run('xcrun', '--sdk', 'macosx', 'swiftc', '-target', target, '-O', '-wmo',
                '-parse-as-library', '-emit-object',
                la_dir / 'PenDockAttributes.swift', la_dir / 'PenLiveActivityBridge.swift',
                '-o', bridge_obj, env=la_env)
            run('xcrun', '--sdk', 'macosx', 'swiftc', '-target', target, '-O',
                app_obj, bridge_obj,
                '-framework', 'AppKit', '-framework', 'QuartzCore', '-framework', 'CoreBluetooth', '-framework', 'IOKit', '-framework', 'CoreGraphics',
                '-Xlinker', '-weak_framework', '-Xlinker', 'ActivityKit',
                '-Xlinker', '-weak_framework', '-Xlinker', 'SwiftUI',
                '-Xlinker', '-rpath', '-Xlinker', '/usr/lib/swift',
                '-o', executable, env=la_env)
        appex = app / 'Contents/PlugIns/XiaomiPenLiveActivity.appex'
        appex_bin = appex / 'Contents/MacOS'
        appex_bin.mkdir(parents=True, exist_ok=True)
        appex_target = target.replace('macos27.0', 'macos27.3')
        run('xcrun', '--sdk', 'macosx', 'swiftc', '-target', appex_target, '-O',
            '-parse-as-library', '-application-extension',
            '-framework', 'WidgetKit', '-framework', 'SwiftUI', '-framework', 'ActivityKit',
            la_dir / 'PenDockAttributes.swift', la_dir / 'XiaomiPenLiveActivityWidget.swift',
            '-o', appex_bin / 'XiaomiPenLiveActivity', env=la_env)
        appex_info = dict(
            CFBundleIdentifier=APPEX_BUNDLE_ID,
            CFBundleName='XiaomiPenLiveActivity',
            CFBundleDisplayName='Xiaomi Pen Live Activity',
            CFBundleExecutable='XiaomiPenLiveActivity',
            CFBundleInfoDictionaryVersion='6.0',
            CFBundlePackageType='XPC!',
            CFBundleSupportedPlatforms=['MacOSX'],
            CFBundleVersion='8',
            CFBundleShortVersionString='0.8',
            LSMinimumSystemVersion='27.3',
            NSExtension=dict(NSExtensionPointIdentifier='com.apple.widgetkit-extension'),
        )
        (appex / 'Contents/Info.plist').write_bytes(plistlib.dumps(appex_info))
    else:
        run(*common, '-fobjc-arc', '-framework', 'AppKit', '-framework', 'QuartzCore',
            '-framework', 'CoreBluetooth', '-framework', 'IOKit', '-framework', 'CoreGraphics',
            ROOT / 'src/xiaomi-pen-status.m', '-o', executable)

    info = dict(
        CFBundleIdentifier=BUNDLE_ID,
        CFBundleName='Xiaomi Pen',
        CFBundleDisplayName='Xiaomi Pen',
        CFBundleExecutable='xiaomi-pen-status',
        CFBundlePackageType='APPL',
        CFBundleVersion='8',
        CFBundleShortVersionString='0.8',
        CFBundleIconFile='AppIcon',
        NSHighResolutionCapable=True,
        LSMinimumSystemVersion='27.0',
        LSUIElement=True,
        NSBluetoothAlwaysUsageDescription='连接磁吸位置检测到的小米焦点触控笔，接收笔压和按键。',
    )
    if live_activity_enabled:
        info['NSSupportsLiveActivities'] = True
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps(info))
    shutil.copy2(ROOT / 'assets/AppIcon.icns', resources / 'AppIcon.icns')
    shutil.copy2(ROOT / 'README.md', resources / 'README.md')
    shutil.copy2(ROOT / 'UPSTREAM.json', resources / 'UPSTREAM.json')
    shutil.copytree(ROOT / 'licenses', resources / 'licenses')
    shutil.copytree(ROOT / 'docs', resources / 'docs', ignore=shutil.ignore_patterns('.*'))

    if appex is not None:
        run('codesign', '--force', '--sign', sign_identity, '--pagesize', '4096',
            '--identifier', APPEX_BUNDLE_ID, appex)
    # Neither a local certificate nor an ad-hoc signature grants private Bluetooth access.
    run('codesign', '--force', '--sign', sign_identity, '--pagesize', '4096',
        '--entitlements', ROOT / 'src/status.entitlements', app)
    for verify_target in ([app, appex] if appex is not None else [app]):
        run('codesign', '--verify', '--strict', verify_target)

    dr = requirement(app)
    if sign_identity != '-' and ('cdhash ' in dr or BUNDLE_ID not in dr):
        raise SystemExit('Unstable designated requirement: ' + dr)
    manifest = dict(
        designated_requirement=dr,
        version=3,
        app_version='0.8',
        target=target,
        daemon_required=False,
        live_activity_enabled=live_activity_enabled,
        live_activity_sdk_version=la_sdk['sdk_version'] if live_activity_enabled else None,
        app_executable_sha256=sha(executable),
    )
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps(manifest, indent=2))
    return app


def install_user(app_src: Path, install_dir: Path, enable_agent: bool, migrate=False):
    install_dir.mkdir(parents=True, exist_ok=True)
    dest = install_dir / APP_NAME
    if dest.exists():
        if not migrate:
            check_update(dest,app_src)
        if sha(dest/'Contents/MacOS/xiaomi-pen-status') == sha(app_src/'Contents/MacOS/xiaomi-pen-status'):
            run('codesign','--verify','--strict','--deep',dest)
            print('Already installed. Keeping the running instance.')
            return
        shutil.rmtree(dest)
    shutil.copytree(app_src, dest, symlinks=True)
    if enable_agent:
        AGENT_PLIST.parent.mkdir(parents=True, exist_ok=True)
        agent = dict(
            Label=BUNDLE_ID,
            RunAtLoad=True,
            ThrottleInterval=30,
            LimitLoadToSessionType='Aqua',
            ProgramArguments=[str(dest / 'Contents/MacOS/xiaomi-pen-status'), '--menu'],
        )
        AGENT_PLIST.write_bytes(plistlib.dumps(agent))
        uid = os.getuid()
        subprocess.run(['launchctl', 'bootout', f'gui/{uid}', str(AGENT_PLIST)], check=False)
        subprocess.run(['launchctl', 'bootstrap', f'gui/{uid}', str(AGENT_PLIST)], check=False)
    print(f'Installed {dest}' + (f' and LaunchAgent {AGENT_PLIST}' if enable_agent else ''))


def uninstall_user(install_dir: Path):
    uid = os.getuid()
    if AGENT_PLIST.exists():
        subprocess.run(['launchctl', 'bootout', f'gui/{uid}', str(AGENT_PLIST)], check=False)
        AGENT_PLIST.unlink()
    dest = install_dir / APP_NAME
    if dest.exists():
        shutil.rmtree(dest)
    print(f'Uninstalled {dest} and {AGENT_PLIST}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT / 'dist', help='Output directory for Xiaomi Pen.app')
    parser.add_argument('--target', choices=('arm64-apple-macos27.0', 'arm64e-apple-macos27.0'),
                        default='arm64-apple-macos27.0', help='Mach-O target triple (use arm64 on standard macOS)')
    parser.add_argument('--live-activity', choices=('auto', 'on', 'off'), default='auto')
    parser.add_argument('--sdk-developer-dir', default=None)
    parser.add_argument('--sign', help='Default: pinned local certificate. Use - for disposable tests.')
    parser.add_argument('--check-against', type=Path, help='Check both build identities before deployment')
    parser.add_argument('--migrate-identity', action='store_true', help='Allow an explicit one-time signing change')
    parser.add_argument('--install', action='store_true', help='Install into --install-dir and user LaunchAgent')
    parser.add_argument('--install-dir', type=Path, default=Path('/Applications'))
    parser.add_argument('--no-agent', action='store_true', help='Skip ~/Library/LaunchAgents registration on --install')
    parser.add_argument('--uninstall', action='store_true', help='Remove installed app and user LaunchAgent')
    args = parser.parse_args()

    if args.uninstall:
        uninstall_user(args.install_dir)
        return
    app = build_app(args.out.resolve(), args.target, args.live_activity, args.sdk_developer_dir, resolve_signer(args.sign))
    if args.check_against:
        check_update(args.check_against, app)
    if args.install:
        install_user(app, args.install_dir.expanduser().resolve(), enable_agent=not args.no_agent, migrate=args.migrate_identity)


if __name__ == '__main__':
    main()
