#!/usr/bin/env python3
"""Verify native original FEng response/target/event decoding and dispatch.

Original FNGs, DOL, ELF and English data remain private inputs. Reports contain
authored original menu content and also belong outside source Git.
"""
import argparse
from collections import Counter
import ctypes as c
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from frontend_fng_layout import chunks, children, tags, parse_package


class Span(c.Structure):
    _fields_ = [('data', c.c_void_p), ('bytes', c.c_size_t)]
class Package(c.Structure):
    _fields_ = [(name, Span) for name in ('source', 'types', 'names', 'requests', 'objects')]+[
        ('name', c.c_char_p), ('filename', c.c_char_p)]+[(name, c.c_uint32) for name in
        ('flags', 'resources', 'objects_count', 'roots', 'buttons', 'opaque')]
class Object(c.Structure):
    _fields_ = [(name, Span) for name in ('chunk', 'tags', 'static_data')]+[
        (name, c.c_uint32) for name in ('type', 'guid', 'parent', 'name_hash', 'flags', 'resource', 'scripts')]+[('has_parent', c.c_bool)]
class Script(c.Structure):
    _fields_ = [('tags', Span)]+[(name, c.c_uint32) for name in ('id', 'flags', 'tracks', 'chain')]+[
        ('length', c.c_int32), ('data_bytes', c.c_size_t), ('has_chain', c.c_bool)]
class Table(c.Structure):
    _fields_ = [('tags', Span), ('responses', c.c_uint32), ('commands', c.c_uint32)]
class Response(c.Structure):
    _fields_ = [('tags', Span), ('message', c.c_uint32), ('commands', c.c_uint32)]
class Command(c.Structure):
    _fields_ = [('id', c.c_uint32), ('parameter', c.c_uint32), ('target', c.c_uint32),
                ('string', c.c_char_p), ('string_bytes', c.c_size_t), ('kind', c.c_int)]
class Targets(c.Structure):
    _fields_ = [('tags', Span), ('count', c.c_uint32)]
class TargetList(c.Structure):
    _fields_ = [('guids', Span), ('message', c.c_uint32), ('count', c.c_uint32)]
class Events(c.Structure):
    _fields_ = [('records', Span), ('count', c.c_uint32), ('length', c.c_int32)]
class Event(c.Structure):
    _fields_ = [('message', c.c_uint32), ('target', c.c_uint32), ('time', c.c_uint32)]
VISITOR = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.POINTER(Command))
CURRENT = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.POINTER(c.c_uint32))
EVENT_VISITOR = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.POINTER(Event))


def signature(lib, name, args, result=c.c_bool):
    fn = getattr(lib, name)
    fn.argtypes, fn.restype = args, result
    return fn


def bind(lib):
    P = c.POINTER
    functions = {
        'package': ('mw_feng_package_open', [P(Package), c.c_void_p, c.c_size_t]),
        'object': ('mw_feng_object', [P(Package), c.c_uint32, P(Object)]),
        'script': ('mw_feng_object_script', [P(Object), c.c_uint32, P(Script)]),
        'package_messages': ('mw_feng_package_messages', [P(Package), P(Table)]),
        'object_messages': ('mw_feng_object_messages', [P(Object), P(Table)]),
        'response': ('mw_feng_response_find', [P(Table), c.c_uint32, P(Response)]),
        'command': ('mw_feng_response_command', [P(Response), c.c_uint32, P(Command)]),
        'targets': ('mw_feng_package_targets', [P(Package), P(Targets)]),
        'target_list': ('mw_feng_targets_find', [P(Targets), c.c_uint32, P(TargetList)]),
        'guid': ('mw_feng_target_guid', [P(TargetList), c.c_uint32, P(c.c_uint32)]),
        'events': ('mw_feng_script_events', [P(Script), P(Events)]),
        'event': ('mw_feng_event', [P(Events), c.c_uint32, P(Event)]),
    }
    result = {key: signature(lib, name, args) for key, (name, args) in functions.items()}
    result['visit'] = signature(lib, 'mw_feng_response_visit', [P(Response), VISITOR, c.c_void_p], c.c_int)
    result['dispatch'] = signature(lib, 'mw_feng_response_dispatch', [P(Response), CURRENT, VISITOR, c.c_void_p], c.c_int)
    result['event_visit'] = signature(lib, 'mw_feng_events_visit', [P(Events), c.c_int32, c.c_int32, EVENT_VISITOR, c.c_void_p], c.c_int)
    return result


def response_records(raw):
    result, current, command = [], None, None
    for label, payload, _ in tags(raw, 0, len(raw)):
        if label == 'Mi':
            current = {'message': struct.unpack('<I', payload)[0], 'commands': []}
            result.append(current)
        elif label == 'MC':
            current['declared'] = struct.unpack('<I', payload)[0]
        elif label == 'Ri':
            command = {'id': struct.unpack('<I', payload)[0], 'parameter': 0, 'target': 0, 'string': None}
            current['commands'].append(command)
        elif label == 'Ru':
            command['parameter'] = struct.unpack('<I', payload)[0]
        elif label == 'Rs':
            command['string'] = payload.split(b'\0', 1)[0].decode('ascii')
        elif label == 'Rt':
            command['target'] = struct.unpack('<I', payload)[0]
        else:
            raise ValueError('Unknown response tag '+label)
    assert all(len(r['commands']) == r['declared'] for r in result)
    return result


def compare_table(api, table, expected, totals):
    assert table.responses == len(expected)
    assert table.commands == sum(len(r['commands']) for r in expected)
    for response in expected:
        view = Response()
        assert api['response'](c.byref(table), response['message'], c.byref(view))
        assert view.commands == len(response['commands'])
        visited = []
        @VISITOR
        def visitor(_, p):
            x = p.contents
            visited.append({'id': x.id, 'parameter': x.parameter, 'target': x.target,
                            'string': x.string.decode('ascii') if x.string else None})
            return True
        assert api['visit'](c.byref(view), visitor, None) == 0
        assert visited == response['commands']
        for index, original in enumerate(response['commands']):
            command = Command()
            assert api['command'](c.byref(view), index, c.byref(command))
            assert command.id == original['id']
            totals['commands'] += 1
        totals['responses'] += 1


def corpus(api, directory, inventory):
    totals = Counter()
    selected = {}
    for item in inventory['packages']:
        path = directory/item['name']
        raw = path.read_bytes()
        assert hashlib.sha256(raw).hexdigest() == item['decoded_sha256']
        storage = c.create_string_buffer(raw)
        package = Package()
        assert api['package'](c.byref(package), storage, len(raw)), path.name
        top = children(raw, list(chunks(raw, 0, len(raw)))[0])
        package_responses = next(r for r in top if r['name'] == 'PkgR')
        expected = response_records(raw[package_responses['start']:package_responses['end']])
        table = Table()
        assert api['package_messages'](c.byref(package), c.byref(table)), path.name
        compare_table(api, table, expected, totals)
        target_chunk = next(r for r in top if r['name'] == 'Targ')
        target_table = Targets()
        assert api['targets'](c.byref(package), c.byref(target_table)), path.name
        target_data = []
        for name, payload, _ in tags(raw, target_chunk['start'], target_chunk['end']):
            if name == 'Mt':
                message, *guids = struct.unpack('<'+'I'*(len(payload)//4), payload)
                target_data.append({'message': message, 'guids': guids})
                target_list = TargetList()
                assert api['target_list'](c.byref(target_table), message, c.byref(target_list))
                assert target_list.count == len(guids)
                for index, expected_guid in enumerate(guids):
                    guid = c.c_uint32()
                    assert api['guid'](c.byref(target_list), index, c.byref(guid)) and guid.value == expected_guid
                    totals['target_guids'] += 1
                totals['target_lists'] += 1
        parsed = parse_package(raw)
        object_data = []
        for index, original in enumerate(parsed['objects']):
            obj = Object()
            assert api['object'](c.byref(package), index, c.byref(obj))
            assert obj.guid == original['guid']
            response_chunks = [r for r in original['deferred_chunks'] if r['name'] == 'MsgR']
            expected = response_records(bytes.fromhex(response_chunks[0]['payload_hex'])) if response_chunks else []
            table = Table()
            assert api['object_messages'](c.byref(obj), c.byref(table)), (path.name, obj.guid)
            compare_table(api, table, expected, totals)
            for script_index, original_script in enumerate(original['scripts']):
                script, events = Script(), Events()
                assert api['script'](c.byref(obj), script_index, c.byref(script))
                assert api['events'](c.byref(script), c.byref(events)), (path.name, obj.guid, script.id)
                assert events.count == len(original_script['events'])
                for event_index, expected_event in enumerate(original_script['events']):
                    event = Event()
                    assert api['event'](c.byref(events), event_index, c.byref(event))
                    assert (event.message, event.target, event.time) == (expected_event['event_id'], expected_event['target'], expected_event['time_units'])
                    totals['events'] += 1
                totals['scripts'] += 1
            if expected:
                object_data.append({'guid': obj.guid, 'name_hash': obj.name_hash,
                                    'text': original.get('string_text'), 'responses': expected})
            totals['objects'] += 1
        if path.name in ('MainMenu.fng', 'MW_LS_Splash.fng'):
            selected[path.name] = {'package_responses': response_records(raw[package_responses['start']:package_responses['end']]),
                                   'target_lists': target_data, 'object_responses': object_data}
        totals['packages'] += 1
    return dict(totals), selected


def tag(name, payload):
    return name.encode('ascii')+struct.pack('<H', len(payload))+payload


def response_bytes(commands, message=123):
    raw = tag('Mi', struct.pack('<I', message))+tag('MC', struct.pack('<I', len(commands)))
    for ident, param, target in commands:
        raw += tag('Ri', struct.pack('<I', ident))
        raw += tag('Ru', struct.pack('<I', param))+tag('Rt', struct.pack('<I', target))
    return raw


class Original:
    """Original response/event code; only external effects/lookup providers mocked."""
    def __init__(self, path):
        from vehicle_dol import DolImage
        from unicorn import Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE, ppc_const as r
        raw = path.read_bytes()
        assert hashlib.sha256(raw).hexdigest() == '33c5eae699f871beac059b6932475cad5e9f610bb2b2298e046d043757b94166'
        self.image = DolImage(raw)
        self.u = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        self.r = r
        self.u.mem_map(0x80000000, 0x1800000)
        for section in self.image.sections:
            self.u.mem_write(section.address, self.image.read(section.address, section.size))
        self.u.mem_map(0x60000000, 0x100000)
        self.u.mem_map(0x70000000, 0x20000)
        self.done = False
        def hook(u, pc, _size, _data):
            get = lambda n: u.reg_read(getattr(r, 'UC_PPC_REG_'+str(n)))
            if pc == 0x600ffffc:
                self.done = True
                u.emu_stop()
                return
            if pc == 0x801876f8:  # QueueMessage external effect provider.
                self.trace.append(('queue', get(4), get(7), get(8)))
            elif pc == 0x801877c4:
                self.trace.append(('game_sync', get(4)))
            elif pc == 0x8018a2f0:  # FindObjectByGUID provider, no patched code.
                u.reg_write(r.UC_PPC_REG_3, self.lookup(get(4)))
            elif pc == 0x8018acf4:
                self.trace.append(('button', get(4), get(5)))
            elif pc == 0x80189034:  # FindScript provider.
                u.reg_write(r.UC_PPC_REG_3, self.script_pointers.get(get(4), 0))
            elif pc == 0x80189398:  # SetCurrentScript provider; original resets time afterward.
                self.u.mem_write(0x60002054, struct.pack('>I', get(4)))
                ident = struct.unpack('>I', bytes(u.mem_read(get(4)+0x30, 4)))[0]
                self.trace.append(('script', ident))
            elif pc == 0x8018590c:
                self.trace.append(('input', get(5)))
            elif any(a <= pc < b for a, b in ((0x8018a344, 0x8018a560), (0x80187fe4, 0x80188478), (0x80185414, 0x801854a4))):
                return
            else:
                raise AssertionError(f'Original dispatch escaped allowed windows: {pc:08x}')
            u.reg_write(r.UC_PPC_REG_PC, u.reg_read(r.UC_PPC_REG_LR))
        self.u.hook_add(UC_HOOK_CODE, hook)

    @staticmethod
    def lookup(guid):
        return 0x60010000+guid*256 if guid in (1, 2, 3) else 0

    def call(self, address, args):
        self.trace, self.done = [], False
        self.u.reg_write(self.r.UC_PPC_REG_1, 0x70010000)
        self.u.reg_write(self.r.UC_PPC_REG_LR, 0x600ffffc)
        for n, value in enumerate(args, 3):
            self.u.reg_write(getattr(self.r, 'UC_PPC_REG_'+str(n)), value & 0xffffffff)
        self.u.emu_start(address, 0x600ffffc, count=100000)
        assert self.u.reg_read(self.r.UC_PPC_REG_PC) == 0x600ffffc
        return self.trace

    def events(self, events, length, start, end, owner=True):
        self.u.mem_write(0x6000100c, struct.pack('>i', length))
        self.u.mem_write(0x60001024, struct.pack('>II', len(events), 0x60007000))
        if events:
            self.u.mem_write(0x60007000, b''.join(struct.pack('>III', *event) for event in events))
        return self.call(0x8018a344, [0x60003000, 0x60004000, 0x60002000 if owner else 0,
                                    0x60001000, start, end])

    def responses(self, commands, current, scripts, control):
        self.script_pointers = {ident: 0x60030000+i*256 for i, ident in enumerate(sorted(set(scripts)|{current}))}
        for ident, pointer in self.script_pointers.items():
            self.u.mem_write(pointer+0x30, struct.pack('>I', ident))
        self.u.mem_write(0x60002054, struct.pack('>I', self.script_pointers[current]))
        self.u.mem_write(0x60005010, struct.pack('>II', len(commands), 0x60006000))
        if commands:
            self.u.mem_write(0x60006000, b''.join(struct.pack('>III', *row) for row in commands))
        return self.call(0x80187fe4, [0x60004000, 0x60005000, 0x60002000, 0x60003000, control])


def original_comparisons(api, path):
    original = Original(path)
    event_cases, response_cases = 0, 0
    rng = random.Random(1200)
    for trial in range(120):
        length = rng.choice((0, 1, 20, 400, 1600))
        raw_events = sorted([(rng.choice((10, 20, 0x1b3909aa)), rng.choice((0, 1, 2, 9, 0xffffffff, 0xfffffffc, 0xfffffffb, 0xfffffffa)),
                              rng.randrange(length+2)) for _ in range(rng.randrange(12))], key=lambda row: row[2])
        packed = b''.join(struct.pack('<III', *row) for row in raw_events)
        storage = c.create_string_buffer(packed)
        events = Events(Span(c.addressof(storage), len(packed)), len(raw_events), length)
        boundaries = (-1, 0, 1, length, length+1)
        for start in boundaries:
            for end in boundaries:
                for owner in (False, True):
                    trace = []
                    @EVENT_VISITOR
                    def visit(_, pointer):
                        event = pointer.contents
                        target, message = event.target, event.message
                        if target == 0xffffffff:
                            trace.append(('game_sync', message))
                        elif target in (0xfffffffc, 0xfffffffb, 0xfffffffa):
                            trace.append(('queue', message, target, 0))
                        elif message == 0x1b3909aa:
                            value = original.lookup(target)
                            trace.append(('button', value, 1))
                        elif target == 0:
                            trace.append(('queue', message, 0, 0))
                        elif owner:
                            trace.append(('queue', message, original.lookup(target), 0))
                        return True
                    assert api['event_visit'](c.byref(events), start, end, visit, None) == 0
                    expected = original.events(raw_events, length, start, end, owner)
                    assert trace == expected, (raw_events, length, start, end, owner, trace, expected)
                    event_cases += 1
    for trial in range(600):
        existing, current = {10, 20, 30}, rng.choice((10, 20, 30))
        def action():
            ident = rng.choice((0, 1, 2, 3, 257, 260))
            parameter = rng.choice((10, 20, 30, 40)) if ident == 0 else rng.randrange(4)
            return ident, parameter, rng.choice((0, 1, 9, 0xfffffffc, 0xffffffff))
        def block(depth):
            result = [action() for _ in range(rng.randrange(4))]
            if depth and rng.randrange(3):
                result += [(rng.choice((768, 769)), rng.choice((10, 20, 30, 40)), 0)]
                result += block(depth-1)
                if rng.randrange(2):
                    result += [(1280, 0, 0)]+block(depth-1)
                result += [(1281, 0, 0)]
            return result
        commands = block(3)
        if not commands:
            commands = [action()]
        raw = response_bytes(commands)
        storage = c.create_string_buffer(raw)
        response = Response(Span(c.addressof(storage), len(raw)), 123, len(commands))
        trace, state, control = [], [current], rng.randrange(256)
        @CURRENT
        def current_script(_, out):
            out[0] = state[0]
            return True
        @VISITOR
        def visit(_, pointer):
            item = pointer.contents
            if item.id == 0:
                if item.parameter in existing|{current}:
                    state[0] = item.parameter
                    trace.append(('script', item.parameter))
            elif item.id in (1, 2, 3):
                target = (item.target if item.target in (0xfffffffc, 0xffffffff) else original.lookup(item.target)) if item.id == 1 else 0xffffffff if item.id == 2 else 0xfffffffb
                trace.append(('queue', item.parameter, target, control))
            elif item.id == 257:
                trace.append(('input', int(item.parameter == 1)))
            else:
                raise AssertionError(item.id)
            return True
        assert api['dispatch'](c.byref(response), current_script, visit, None) == 0
        expected = original.responses(commands, current, existing, control)
        assert trace == expected, (commands, current, trace, expected)
        response_cases += 1
    return {'event_range_destination_cases': event_cases, 'nested_response_dispatch_cases': response_cases,
            'mismatches': 0,
            'original_windows': ['8018a344..8018a560', '80187fe4..80188478', '80185414..801854a4'],
            'limits': 'External object/script lookup and effects are mocked; original range, branches and routing instructions execute unchanged.'}


def malformed_checks(api):
    checked = 0
    def object_table(raw):
        storage = c.create_string_buffer(raw)
        obj = Object()
        obj.chunk = Span(c.addressof(storage), len(raw))
        return storage, obj
    def wrap(raw, name=b'MsgR'):
        return name+struct.pack('<I', len(raw))+raw
    def rejected(raw):
        nonlocal checked
        storage, obj = object_table(raw)
        out = Table()
        c.memset(c.byref(out), 0xa5, c.sizeof(out))
        before = bytes(out)
        assert not api['object_messages'](c.byref(obj), c.byref(out))
        assert bytes(out) == before
        checked += 1
    good = wrap(response_bytes([(0, 10, 0)]))
    for n in range(1, len(good)):
        rejected(good[:n])
    mi, mc = tag('Mi', struct.pack('<I', 123)), tag('MC', struct.pack('<I', 1))
    ri, ru, rt = tag('Ri', struct.pack('<I', 0)), tag('Ru', struct.pack('<I', 10)), tag('Rt', struct.pack('<I', 0))
    for raw in (mi, mc, mi+mc+ri, mi+mc+ri+ru, mi+mc+ri+ru+ru+rt,
                mi+mc+ri+rt, mi+mc+ri+rt+rt+ru,
                tag('Mi', b'123')+mc+ri+ru+rt,
                mi+tag('MC', struct.pack('<I', 65537))+ri+ru+rt,
                mi+mc+ri+tag('Rs', b'wrong\0')+rt,
                mi+mc+ri+ru+tag('Rt', b'123'),
                mi+mc+ri+ru+rt+tag('ZZ', b''),
                response_bytes([(768, 10, 0)]), response_bytes([(1280, 0, 0)]),
                response_bytes([(1281, 0, 0)]),
                response_bytes([(768, 10, 0), (1280, 0, 0), (1280, 0, 0), (1281, 0, 0)]),
                response_bytes([(768, 10, 0)]*65+[(1281, 0, 0)]*65)):
        rejected(wrap(raw))
    raw = wrap(response_bytes([(260, 0, 0), (900, 0, 0)]))
    storage, obj = object_table(raw)
    table, response = Table(), Response()
    assert api['object_messages'](c.byref(obj), c.byref(table))
    assert api['response'](c.byref(table), 123, c.byref(response))
    kinds = []
    @VISITOR
    def visitor(_, p):
        kinds.append(p.contents.kind)
        return True
    assert api['visit'](c.byref(response), visitor, None) == 0 and kinds == [2, 3]
    @CURRENT
    def current(_, out):
        out[0] = 10
        return True
    kinds.clear()
    assert api['dispatch'](c.byref(response), current, visitor, None) == 2 and not kinds
    @VISITOR
    def stop(_, _p):
        return False
    assert api['visit'](c.byref(response), stop, None) == 3
    for raw in (tag('EV', b''), tag('EV', b'\0'*11),
                tag('EV', struct.pack('<6I', 1, 0, 2, 2, 0, 1)),
                tag('EV', b'\0'*12)*2, b'EV\xff\xff\0'):
        storage = c.create_string_buffer(raw)
        script = Script()
        script.tags, script.length = Span(c.addressof(storage), len(raw)), 100
        events = Events()
        c.memset(c.byref(events), 0xa5, c.sizeof(events))
        before = bytes(events)
        assert not api['events'](c.byref(script), c.byref(events)) and bytes(events) == before
        checked += 1
    for raw in (b'Tc\xff\xff', tag('Mt', b'\0'*8),
                tag('Tc', struct.pack('<I', 2))+tag('Mt', b'\0'*8),
                tag('Tc', struct.pack('<I', 1))+tag('Mt', b'\0'*7)):
        packed = wrap(wrap(raw, b'Targ'), b'FEn\xe7')
        storage = c.create_string_buffer(packed)
        package = Package()
        package.source = Span(c.addressof(storage), len(packed))
        out = Targets()
        c.memset(c.byref(out), 0xa5, c.sizeof(out))
        before = bytes(out)
        assert not api['targets'](c.byref(package), c.byref(out)) and bytes(out) == before
        checked += 1
    return {'rejected_malformed_or_truncated': checked,
            'unsupported_commands_explicit': True, 'visitor_cancellation_checked': True,
            'failed_outputs_preserved': True}


def sanitized_checks(root, temporary, paths):
    source = Path(temporary)/'messages-asan.c'
    source.write_text(r'''
#include "mw_feng_messages.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put(unsigned char*p,unsigned x){p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static bool consume(void*user,const MwFengCommand*c){(*(unsigned*)user)++;assert(c->kind<=MW_FENG_COMMAND_UNSUPPORTED);return true;}
static void check_table(const MwFengMessageTable*t){
 size_t at=0;unsigned visited=0;
 while(at<t->tags.bytes){const unsigned char*p=t->tags.data+at;unsigned n=p[2]|(unsigned)p[3]<<8;
  if(p[0]=='M'&&p[1]=='i'){unsigned id=p[4]|(unsigned)p[5]<<8|(unsigned)p[6]<<16|(unsigned)p[7]<<24;MwFengResponse r;
   assert(mw_feng_response_find(t,id,&r));assert(mw_feng_response_visit(&r,consume,&visited)==MW_FENG_MESSAGES_OK);}
  at+=4+n;
 }
 assert(visited==t->command_count);
}
int main(int argc,char**argv){
 unsigned char raw[48]={0};memcpy(raw,"MsgR",4);put(raw+4,40);
 const char*names[]={"Mi","MC","Ri","Ru","Rt"};unsigned values[]={123,1,0,10,0};
 for(unsigned i=0;i<5;i++){unsigned char*p=raw+8+i*8;memcpy(p,names[i],2);p[2]=4;put(p+4,values[i]);}
 for(unsigned n=1;n<sizeof(raw);n++){unsigned char*p=malloc(n);assert(p);memcpy(p,raw,n);MwFengObject o={0};o.chunk=(MwFengSpan){p,n};MwFengMessageTable out;memset(&out,0xa5,sizeof(out));unsigned char old[sizeof(out)];memcpy(old,&out,sizeof(out));assert(!mw_feng_object_messages(&o,&out));assert(!memcmp(old,&out,sizeof(out)));free(p);}
 size_t objects=0,scripts=0;
 for(int i=1;i<argc;i++){FILE*f=fopen(argv[i],"rb");assert(f&&!fseek(f,0,SEEK_END));long z=ftell(f);assert(z>0&&z<=64*1024*1024&&!fseek(f,0,SEEK_SET));size_t n=(size_t)z;unsigned char*rawdata=malloc(n);assert(rawdata&&fread(rawdata,1,n,f)==n&&!fclose(f));MwFengPackage p;
  assert(mw_feng_package_open(&p,rawdata,n));MwFengMessageTable table;MwFengTargets targets;assert(mw_feng_package_messages(&p,&table));check_table(&table);assert(mw_feng_package_targets(&p,&targets));
  for(unsigned j=0;j<p.object_count;j++){MwFengObject o;assert(mw_feng_object(&p,j,&o));assert(mw_feng_object_messages(&o,&table));check_table(&table);
   for(unsigned k=0;k<o.script_count;k++){MwFengScriptView script;MwFengEvents ev;assert(mw_feng_object_script(&o,k,&script)&&mw_feng_script_events(&script,&ev));for(unsigned e=0;e<ev.count;e++){MwFengEvent event;assert(mw_feng_event(&ev,e,&event));}scripts++;}objects++;}
  free(rawdata);
 }
 printf("PASS %zu %zu\n",objects,scripts);return 0;
}
''')
    binary = Path(temporary)/'messages-asan'
    subprocess.run(['cc', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-pedantic',
                    '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie',
                    '-I'+str(root/'include'), str(source), str(root/'source_bmw/mw_feng_messages.c'),
                    str(root/'source_bmw/mw_feng_package.c'), '-lm', '-o', str(binary)], check=True)
    result = subprocess.run([str(binary), *map(str, paths)], check=True, capture_output=True, text=True)
    if result.stdout.strip() != 'PASS 11495 31036':
        raise AssertionError(result.stdout)
    return {'address': True, 'undefined': True, 'objects': 11495, 'scripts': 31036,
            'exact_allocated_header_truncations': 47}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--packages', type=Path, required=True)
    parser.add_argument('--inventory', type=Path, required=True)
    parser.add_argument('--dol', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    inventory = json.loads(args.inventory.read_text())
    with tempfile.TemporaryDirectory(prefix='mw-feng-messages-') as temporary:
        shared = Path(temporary)/'messages.so'
        subprocess.run(['cc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-pedantic', '-shared', '-fPIC',
                        '-I'+str(root/'include'), str(root/'source_bmw/mw_feng_messages.c'),
                        str(root/'source_bmw/mw_feng_package.c'), '-lm', '-o', str(shared)], check=True)
        api = bind(c.CDLL(str(shared)))
        counts, selected = corpus(api, args.packages, inventory)
        malformed = malformed_checks(api)
        oracle = original_comparisons(api, args.dol) if args.dol else None
        sanitized = sanitized_checks(root, temporary, [args.packages/row['name'] for row in inventory['packages']])
    report = {'schema': 1, 'native_decoding': counts, 'original_dispatch': oracle,
              'malformed_checks': malformed, 'sanitizers': sanitized,
              'selected_authored_messages': selected,
              'limits': ['No platform effects or queue/controller integration is implemented by these visitors.']}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({key: value for key, value in report.items() if key != 'selected_authored_messages'}))


if __name__ == '__main__':
    main()
