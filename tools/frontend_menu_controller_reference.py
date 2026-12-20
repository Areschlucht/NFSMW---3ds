#!/usr/bin/env python3
"""Read original Main/Alias activation data and execute their option setup.

Bounded original Setup instructions run unchanged; object allocation,
IconOption construction and renderer/database side effects are mock providers.
No assets, menu state or running game are changed. Private JSON contains
original FNG/layout/localization data and stays outside source Git.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from frontend_fng_layout import parse_package
from material_recovery_vehicle import texture_hash
from mw_debug_info import DebugInfo
from race_display_text import language_entries
from vehicle_dol import DolImage

DOL_SHA = '33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
ELF_SHA = '6ee16d55d92ad1b337a9b655989c32b2976f95e7c64e148cf83f482c613f79f7'
MAIN = [(0x03704f3d, 0x5815a2b5), (0x9a962438, 0xcc8cb746),
        (0x4e6fbb02, 0x54020a7a), (0xb0c46023, 0x1afd5be6),
        (0x6b303856, 0xbcb18f38), (0x3058fe37, 0x19a8c0af)]
ALIAS = [(0x43798644, 0x55423473), (0x2287e063, 0x0018ecff),
         (0x228b7e32, 0x001c8ace), (0x0d9035ce, 0x56b00632)]
FNGS = ('MainMenu.fng', 'MainMenu_Sub.fng', 'MC_ProfileManager.fng',
        'MC_Main_GC.fng', 'MC_List.fng', 'MC_DeleteProfile.fng')


class SetupReference:
    def __init__(self, dol, elf):
        from unicorn import Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE, ppc_const as r
        raw = dol.read_bytes()
        if hashlib.sha256(raw).hexdigest() != DOL_SHA or hashlib.sha256(elf.read_bytes()).hexdigest() != ELF_SHA:
            raise ValueError('Original USA executable/debug identities differ')
        image = DolImage(raw)
        self.image = image
        with DebugInfo(elf) as debug:
            names = ('Setup__6UIMain', 'Setup__16UIProfileManager',
                     'SetPlayersJoystickPort__17cFrontendDatabaseiSc', 'GetMikeMannBuild__Fv',
                     '__10IconOptionUiUiUi', 'AddOption__16IconScrollerMenuP10IconOption',
                     'FEngSetLanguageHash__FPCcUiUi', 'FEngGetLastButton__FPCc',
                     'SetInitialPos__12IconScrolleri', 'RefreshHeader__16IconScrollerMenu',
                     'UpdateProfileData__6UIMain', 'Refresh__16UIProfileManager',
                     'NotificationMessage__6UIMain', 'NotificationMessage__16IconScrollerMenu',
                     'NotificationMessage__16UIProfileManager', 'IsMemcardEnabled')
            self.symbols = {n: debug.symbols(n)[0] for n in names}
        self.r = r
        self.probe_base = False
        self.probe_refresh = False
        self.u = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        self.u.mem_map(0x80000000, 0x1800000)
        for section in image.sections:
            self.u.mem_write(section.address, image.read(section.address, section.size))
        self.u.mem_map(0x60000000, 0x100000)
        self.u.mem_map(0x70000000, 0x20000)
        self.defaults = {'memcard_enabled': self.word(self.symbols['IsMemcardEnabled']['address']),
                         'mike_mann_build': self.word(0x8041eec8)}
        def hook(u, pc, _size, _context):
            get = lambda n: u.reg_read(getattr(r, 'UC_PPC_REG_'+str(n)))
            if pc == 0x600ffffc:
                u.emu_stop()
                return
            if pc == 0x80208610:  # __builtin_vec_new allocation provider.
                size = get(3)
                if size != 0x5c:
                    raise AssertionError(('Unexpected option allocation', size))
                self.heap += 256
                u.mem_write(self.heap, bytes(256))
                u.reg_write(r.UC_PPC_REG_3, self.heap)
            elif pc == self.address('__10IconOptionUiUiUi'):
                self.options[get(3)] = {'texture_key': get(4), 'label_key': get(5),
                                       'description_key': get(6)}
            elif pc == self.address('AddOption__16IconScrollerMenuP10IconOption'):
                pointer = get(4)
                row = dict(self.options[pointer])
                row['react_immediately'] = self.word(pointer+0x4c) != 0
                self.trace.append({'action': 'add_option', **row})
            elif pc == self.address('FEngSetLanguageHash__FPCcUiUi'):
                self.trace.append({'action': 'language_hash', 'object_hash': get(4), 'label_key': get(5)})
            elif pc == self.address('SetPlayersJoystickPort__17cFrontendDatabaseiSc'):
                self.trace.append({'action': 'joystick_port', 'player': get(4), 'port_word': get(5)})
            elif pc == self.address('FEngGetLastButton__FPCc'):
                u.reg_write(r.UC_PPC_REG_3, self.last_button)
            elif pc == self.address('SetInitialPos__12IconScrolleri'):
                self.trace.append({'action': 'initial_position', 'index': get(4)})
            elif pc == self.address('RefreshHeader__16IconScrollerMenu'):
                self.trace.append({'action': 'refresh_header'})
            elif pc == self.address('UpdateProfileData__6UIMain'):
                self.trace.append({'action': 'update_profile_data'})
            elif pc == self.address('Refresh__16UIProfileManager') and not self.probe_refresh:
                self.trace.append({'action': 'refresh_alias_manager'})
            elif pc == self.address('NotificationMessage__16IconScrollerMenu') and not self.probe_base:
                self.trace.append({'action': 'base_notification', 'message': get(4)})
            elif pc == 0x803a4f50:  # GarageMainScreen::GetInstance provider.
                u.reg_write(r.UC_PPC_REG_3, 0x60006000)
            elif pc == 0x803a54ac:
                self.trace.append({'action': 'update_camera', 'force': get(4)})
            elif pc == 0x8013eb20:
                self.trace.append({'action': 'memcard_enter', 'operation': get(5)})
            elif pc == 0x80133ea0:
                self.trace.append({'action': 'package_switch', 'package': self.string(get(4)),
                                   'arg': get(5), 'mask': get(6), 'suppress_pause': get(7)})
            elif pc == 0x80183b54:  # Hash provider, original strings still selected by original branches.
                text = self.string(get(3))
                self.trace.append({'action': 'hash_string', 'text': text})
                u.reg_write(r.UC_PPC_REG_3, texture_hash(text.upper()))
            elif pc == 0x801343d0:
                self.trace.append({'action': 'package_message', 'message': get(4),
                                   'package': self.string(get(5)), 'object': get(6)})
            elif pc == 0x80161ea4:
                self.trace.append({'action': 'refresh_current_ride'})
            elif pc == 0x80130b24:
                self.trace.append({'action': 'find_object', 'hash': get(4)})
                if get(4) != 0xfb80cdac:
                    raise AssertionError('Unexpected profile object lookup')
                u.reg_write(r.UC_PPC_REG_3, 0x6000a000)
            elif pc in (0x80130bb8, 0x80130c2c):
                assert get(3) == 0x6000a000
                self.trace.append({'action': 'name_visibility', 'visible': pc == 0x80130c2c})
            elif pc == 0x80160b3c:
                u.reg_write(r.UC_PPC_REG_3, 0x60005000)
            elif pc == 0x80132694:
                self.trace.append({'action': 'profile_printf', 'object_hash': get(4),
                                   'format_argument': self.string(get(5))})
            elif pc == 0x80131f40:
                self.trace.append({'action': 'restore_save_color', 'object': get(3), 'color': get(4)})
            elif any(s['address'] <= pc < s['address']+s['size'] for n, s in self.symbols.items()
                     if n in ('Setup__6UIMain', 'Setup__16UIProfileManager', 'GetMikeMannBuild__Fv',
                              'NotificationMessage__6UIMain', 'NotificationMessage__16UIProfileManager') or
                     (self.probe_base and n == 'NotificationMessage__16IconScrollerMenu') or
                     (self.probe_refresh and n == 'Refresh__16UIProfileManager')):
                return
            else:
                raise AssertionError(f'Original Setup escaped allowed path: {pc:08x}')
            u.reg_write(r.UC_PPC_REG_PC, u.reg_read(r.UC_PPC_REG_LR))
        self.u.hook_add(UC_HOOK_CODE, hook)

    def address(self, name):
        return self.symbols[name]['address']

    def word(self, address):
        return struct.unpack('>I', bytes(self.u.mem_read(address, 4)))[0]

    def string(self, address):
        raw = bytes(self.u.mem_read(address, 256))
        if b'\0' not in raw:
            raise AssertionError('Original menu string exceeds bound')
        return raw.split(b'\0', 1)[0].decode('ascii')

    def run(self, screen, memcard, mike, fade, last_button):
        self.heap, self.options, self.trace, self.last_button = 0x60010000, {}, [], last_button
        u, r = self.u, self.r
        u.mem_write(0x60001000, bytes(0x200))
        u.mem_write(0x6000100c, struct.pack('>I', 0x60004000))
        u.mem_write(0x60004000, screen.encode('ascii')+b'\0')
        u.mem_write(0x60001028, struct.pack('>I', 0x60002000))
        u.mem_write(0x60002020, struct.pack('>HHI', 0, 0, self.address('RefreshHeader__16IconScrollerMenu')))
        u.mem_write(0x6000114c, struct.pack('>I', int(fade)))
        u.mem_write(0x8041c484, struct.pack('>I', 0x60003000))
        u.mem_write(0x60003000, b'\xcc'*0x400)
        u.mem_write(self.address('IsMemcardEnabled'), struct.pack('>I', memcard))
        u.mem_write(0x8041eec8, struct.pack('>I', mike))
        u.reg_write(r.UC_PPC_REG_1, 0x70010000)
        u.reg_write(r.UC_PPC_REG_3, 0x60001000)
        u.reg_write(r.UC_PPC_REG_LR, 0x600ffffc)
        u.reg_write(r.UC_PPC_REG_MSR, 0x2000)
        symbol = 'Setup__6UIMain' if screen == 'MainMenu.fng' else 'Setup__16UIProfileManager'
        u.emu_start(self.address(symbol), 0x600ffffc, count=100000)
        if u.reg_read(r.UC_PPC_REG_PC) != 0x600ffffc:
            raise AssertionError('Original Setup instruction budget exhausted')
        options = [r for r in self.trace if r['action'] == 'add_option']
        expected = (MAIN if memcard else MAIN[:4]+MAIN[5:]) if not mike else [MAIN[i] for i in (1, 2, 3, 5)]
        if screen != 'MainMenu.fng':
            expected = ALIAS
        actual = [(r['texture_key'], r['label_key']) for r in options]
        if actual != expected:
            raise AssertionError((screen, memcard, mike, actual, expected))
        assert all(r['description_key'] == 0 for r in options)
        assert next(r['index'] for r in self.trace if r['action'] == 'initial_position') == last_button
        if screen == 'MainMenu.fng':
            assert self.word(0x600031c0) == 0  # Original inline ResetGameMode.
        return {'screen': screen, 'memcard_enabled': memcard, 'mike_mann_build': mike,
                'fade_immediately': fade, 'last_button': last_button, 'calls': self.trace}

    def notify(self, message, mode=0, previous=0x0c407210, profile=1, autoload=1, stats=0):
        self.trace = []
        u, r = self.u, self.r
        u.mem_write(0x60001000, bytes(0x200))
        u.mem_write(0x6000100c, struct.pack('>I', 0x60004000))
        u.mem_write(0x60004000, b'MainMenu.fng\0')
        u.mem_write(0x6000115c, struct.pack('>I', previous))
        u.mem_write(0x6000116c, struct.pack('>I', stats))
        u.mem_write(0x8041c484, struct.pack('>I', 0x60003000))
        u.mem_write(0x6000300c, struct.pack('>I', profile))
        u.mem_write(0x600031c0, struct.pack('>I', mode))
        u.mem_write(0x8041bbc4, struct.pack('>I', 0x60007000))
        u.mem_write(0x6000708c, struct.pack('>I', autoload))
        u.mem_write(0x8041b96c, struct.pack('>I', 0x60008000))
        u.reg_write(r.UC_PPC_REG_1, 0x70010000)
        u.reg_write(r.UC_PPC_REG_LR, 0x600ffffc)
        for n, value in enumerate((0x60001000, message, 0, 0, 0), 3):
            u.reg_write(getattr(r, 'UC_PPC_REG_'+str(n)), value)
        address = self.address('NotificationMessage__6UIMain')
        u.emu_start(address, 0x600ffffc, count=100000)
        assert u.reg_read(r.UC_PPC_REG_PC) == 0x600ffffc
        assert self.trace[0] == {'action': 'base_notification', 'message': message}
        if message == 0x1265ece9:
            assert self.trace[1:] == [{'action': 'update_camera', 'force': 0}]
        elif message == 0x35f8620b:
            assert self.trace[1:] == ([{'action': 'memcard_enter', 'operation': 0xf1}] if not autoload else [])
            assert self.word(0x6000708c) == 1
        elif message == 0xe1fde1d1:
            destination = next((name for bit, name in ((1, 'MainMenu_Sub.fng'), (0x100, 'MainMenu_Sub.fng'),
                (4, 'MainMenu_Sub.fng'), (0x10, 'MainMenu_Sub.fng'), (0x80, 'MC_ProfileManager.fng'),
                (2, 'ChallengeSeries.fng'), (0x20, 'MyCarsManager.fng')) if mode & bit), None)
            expected = [{'action': 'package_switch', 'package': destination, 'arg': 0, 'mask': 0, 'suppress_pause': 0}] if destination and previous == 0xc407210 else []
            assert self.trace[1:] == expected
        elif message == 0xc519bfc4:
            text = 'GAMESTATS_LEAVE' if stats else 'GAMESTATS_APPEAR'
            expected = [{'action': 'hash_string', 'text': text},
                        {'action': 'package_message', 'message': texture_hash(text), 'package': 'MainMenu.fng', 'object': 0}] if profile else []
            assert self.trace[1:] == expected
            assert self.word(0x6000116c) == ((stats ^ 1) if profile else stats)
        elif message == 0x7e998e5e:
            assert self.trace[1:] == [{'action': 'update_profile_data'}]
        elif message in (0x406415e3, 0x998e9b00):
            assert self.trace[1:] == []
        return {'message': message, 'mode': mode, 'previous_message': previous, 'profile_loaded': profile,
                'autoload_done': autoload, 'stats_showing': stats, 'calls': self.trace}

    def base_noop(self, message, origin):
        """Unknown forwarded game messages must not become invented actions."""
        self.trace, self.probe_base = [], True
        u, r = self.u, self.r
        sentinel = b'\xa5'*0x170
        u.mem_write(0x60001000, sentinel)
        u.reg_write(r.UC_PPC_REG_1, 0x70010000)
        u.reg_write(r.UC_PPC_REG_LR, 0x600ffffc)
        for n, value in enumerate((0x60001000, message, origin, 7, 9), 3):
            u.reg_write(getattr(r, 'UC_PPC_REG_'+str(n)), value)
        u.emu_start(self.address('NotificationMessage__16IconScrollerMenu'), 0x600ffffc, count=100000)
        self.probe_base = False
        assert u.reg_read(r.UC_PPC_REG_PC) == 0x600ffffc
        assert bytes(u.mem_read(0x60001000, len(sentinel))) == sentinel and not self.trace
        return {'message': message, 'origin': origin, 'unchanged_state': True,
                'external_calls': 0, 'original_base_default_noop': True}

    def profile_notify(self, message):
        self.trace = []
        u, r = self.u, self.r
        u.mem_write(0x60001000, bytes(0x200))
        u.mem_write(0x6000100c, struct.pack('>I', 0x60004000))
        u.mem_write(0x60004000, b'MC_ProfileManager.fng\0')
        u.mem_write(0x8041c484, struct.pack('>I', 0x60003000))
        u.mem_write(0x8041b96c, struct.pack('>I', 0x60008000))
        u.reg_write(r.UC_PPC_REG_1, 0x70010000)
        u.reg_write(r.UC_PPC_REG_LR, 0x600ffffc)
        for n, value in enumerate((0x60001000, message, 0, 7, 9), 3):
            u.reg_write(getattr(r, 'UC_PPC_REG_'+str(n)), value)
        address = self.address('NotificationMessage__16UIProfileManager')
        u.emu_start(address, 0x600ffffc, count=100000)
        assert u.reg_read(r.UC_PPC_REG_PC) == 0x600ffffc
        expected = [{'action': 'base_notification', 'message': message}]
        if message == 0x911ab364:
            expected += [{'action': 'package_switch', 'package': 'MainMenu.fng', 'arg': 0,
                          'mask': 0, 'suppress_pause': 0}]
        elif message == 0x35f8620b:
            expected += [{'action': 'refresh_alias_manager'}]
        elif message == 0x7e998e5e:
            expected += [{'action': 'refresh_current_ride'}, {'action': 'refresh_alias_manager'}]
        assert self.trace == expected
        return {'message': message, 'calls': self.trace}

    def profile_refresh(self, loaded):
        self.trace, self.probe_refresh = [], True
        u, r = self.u, self.r
        u.mem_write(0x60001000, bytes(0x200))
        u.mem_write(0x6000100c, struct.pack('>I', 0x60004000))
        u.mem_write(0x60004000, b'MC_ProfileManager.fng\0')
        u.mem_write(0x60001028, struct.pack('>I', 0x60002000))
        u.mem_write(0x60002020, struct.pack('>HHI', 0, 0, self.address('RefreshHeader__16IconScrollerMenu')))
        u.mem_write(0x6000116c, struct.pack('>I', 0x6000b000))
        u.mem_write(0x6000b00c, struct.pack('>I', 0x60009000))
        u.mem_write(0x6000b018, struct.pack('>II', 0xff112233, 0xcccccccc))
        u.mem_write(0x8041c484, struct.pack('>I', 0x60003000))
        u.mem_write(0x6000300c, struct.pack('>I', loaded))
        u.mem_write(0x60003020, struct.pack('>I', 0x6000c000))
        u.mem_write(0x60005000, b'DRIVER\0')
        u.reg_write(r.UC_PPC_REG_1, 0x70010000)
        u.reg_write(r.UC_PPC_REG_LR, 0x600ffffc)
        u.reg_write(r.UC_PPC_REG_3, 0x60001000)
        u.emu_start(self.address('Refresh__16UIProfileManager'), 0x600ffffc, count=100000)
        self.probe_refresh = False
        assert u.reg_read(r.UC_PPC_REG_PC) == 0x600ffffc
        expected = [{'action': 'hash_string', 'text': 'NAME_GROUP'},
                    {'action': 'find_object', 'hash': 0xfb80cdac},
                    {'action': 'name_visibility', 'visible': bool(loaded)}]
        if loaded:
            expected += [{'action': 'profile_printf', 'object_hash': 0xeb406fec, 'format_argument': 'DRIVER'}]
        expected += [{'action': 'restore_save_color', 'object': 0x60009000, 'color': 0xff112233},
                     {'action': 'refresh_header'}]
        assert self.trace == expected and self.word(0x6000b01c) == int(not loaded)
        return {'profile_loaded': loaded, 'save_greyed': not loaded, 'calls': self.trace}


def describe_packages(directory, inventory, language):
    expected = {p['name']: p['decoded_sha256'] for p in inventory['packages']}
    result = {}
    for name in FNGS:
        raw = (directory/name).read_bytes()
        assert hashlib.sha256(raw).hexdigest() == expected[name]
        package = parse_package(raw)
        names = ('OPTION_MASTER', 'ICON_SCROLL_REGION', 'NAME_GROUP', 'GAME STATS GROUP',
                 'TITLE_GROUP', 'HEADERTEXT')+tuple('option_'+str(i) for i in range(1, 13))
        named = {texture_hash(n.upper()): n for n in names}
        named.update({0xb514e2d8: 'PLAYERNAMEGROUP', 0xeb406fec: 'PLAYERNAME_STRING',
                      0x5e7b09c9: 'ICONTITLE', 0x0dfb7a2e: 'ICONTITLESHADOW'})
        rows = []
        for o in package['objects']:
            if o['name_hash'] not in named:
                continue
            row = {key: o[key] for key in ('guid', 'name_hash', 'parent_guid', 'type', 'flags', 'resource_index', 'static')}
            row['role'] = named[o['name_hash']]
            row['static_state_note'] = 'Raw SA, not INIT-evaluated/current controller state'
            if 'string_text' in o:
                row['string_text'] = o['string_text']
                row['string_label_hash'] = o.get('string_label_hash')
            row['init_chain'] = [s.get('chain_to_id') for s in o['scripts'] if s['is_init']]
            rows.append(row)
        events = [{'object_guid': o['guid'], 'script_id': s['id'], 'script_length': s['length_time_units'],
                   'events': s['events']} for o in package['objects'] for s in o['scripts'] if s['events']]
        result[name] = {'sha256': package['source_sha256'], 'objects': len(package['objects']),
                        'dynamic_objects': rows, 'authored_events': events}
    labels = {}
    for key in {pair[1] for pair in MAIN+ALIAS}|{0xb24aae58, 0x1b76f2ce, 0x9ba134fc, 0x9b580a55}:
        row = language.get(key)
        if row:
            labels[f'{key:08x}'] = row['raw'].decode('ascii')
    return result, labels


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('dol', 'elf', 'packages', 'inventory', 'english', 'output'):
        p.add_argument('--'+name, type=Path, required=True)
    args = p.parse_args()
    reference = SetupReference(args.dol, args.elf)
    traces = []
    for screen in ('MainMenu.fng', 'MC_ProfileManager.fng'):
        for memcard in (0, 1):
            for mike in (0, 1):
                for fade in (False, True):
                    for last in (0, 1, 4):
                        traces.append(reference.run(screen, memcard, mike, fade, last))
    packages, labels = describe_packages(args.packages, json.loads(args.inventory.read_text()), language_entries(args.english.read_bytes()))
    notifications = [reference.notify(0x1265ece9), reference.notify(0x7e998e5e)]
    notifications += [reference.notify(0x35f8620b, autoload=value) for value in (0, 1)]
    notifications += [reference.notify(0xe1fde1d1, mode=mode, previous=previous)
                      for mode in (0, 1, 0x100, 4, 0x10, 0x80, 2, 0x20, 0x21)
                      for previous in (0, 0xc407210)]
    notifications += [reference.notify(0xc519bfc4, profile=profile, stats=stats)
                      for profile in (0, 1) for stats in (0, 1)]
    notifications += [reference.notify(message) for message in (0x406415e3, 0x998e9b00)]
    noops = [reference.base_noop(message, origin)
             for message in (0x406415e3, 0x998e9b00) for origin in (0, 0x60009000)]
    profile_notifications = [reference.profile_notify(message) for message in
                             (0x911ab364, 0x35f8620b, 0x7e998e5e, 0xe1fde1d1, 0x406415e3, 0x998e9b00, 0x1265ece9)]
    profile_refresh = [reference.profile_refresh(loaded) for loaded in (0, 1)]
    from capstone import Cs, CS_ARCH_PPC, CS_MODE_32, CS_MODE_BIG_ENDIAN
    disassembler = Cs(CS_ARCH_PPC, CS_MODE_32 | CS_MODE_BIG_ENDIAN)
    selector = []
    for address, mnemonic, operands in ((0x8017252c, 'mr', 'r29, r5'),
                                         (0x801725b4, 'mr', 'r3, r29')):
        instruction = next(disassembler.disasm(reference.image.read(address, 4), address))
        assert instruction.mnemonic == mnemonic and instruction.op_str == operands
        selector.append({'address': f'{address:08x}', 'instruction': mnemonic+' '+operands})
    original_names = [reference.image.c_string(address) for address in (0x803e8758, 0x803e8768, 0x803e8770)]
    assert original_names == ['OPTION_MASTER', 'option_', 'ICON_SCROLL_REGION']
    report = {'schema': 1, 'source_sha256': {'dol': DOL_SHA, 'elf': ELF_SHA},
              'original_setup_cases': len(traces), 'option_order_mismatches': 0,
              'source_default_flags': reference.defaults,
              'source_symbols': reference.symbols, 'traces': traces,
              'original_notification_cases': len(notifications), 'notification_mismatches': 0,
              'notification_traces': notifications,
              'original_base_noop_probes': noops,
              'original_profile_notification_cases': len(profile_notifications),
              'profile_notification_traces': profile_notifications,
              'original_profile_refresh_cases': len(profile_refresh),
              'profile_refresh_traces': profile_refresh,
              'original_constructor_selector': {'instructions': selector, 'caller_argument_strings_r5_r6_r7': original_names,
                  'conclusion': 'Original IconScroller hashes saved r5/master and reads center/hides OPTION_MASTER, not scroll_region.'},
              'packages': packages, 'original_labels': labels,
              'limits': ['Setup/notification/selected Refresh bodies only, not a whole IconScrollerMenu constructor or UI loop.',
                         'Allocation, IconOption construction, database, base notifications, layout and renderer side effects are mocked.',
                         'Dynamic-object SA values require INIT/controller processing before drawing.',
                         'No native runtime or private staging assets are changed.']}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({key: report[key] for key in ('original_setup_cases', 'option_order_mismatches',
                      'original_notification_cases', 'notification_mismatches',
                      'original_profile_notification_cases', 'original_profile_refresh_cases',
                      'source_default_flags', 'limits')}))


if __name__ == '__main__':
    main()
