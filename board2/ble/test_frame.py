"""Exercise HM42 frame transfers over BLE with explicit device and content."""
import argparse
import asyncio
from datetime import datetime
from pathlib import Path
import struct
from time import monotonic
import zlib
from bleak import BleakClient, BleakScanner


def uuid(n):
    return f'0000ff0{n}-0000-1000-8000-00805f9b34fb'


def stamp(mode, crc):
    now = datetime.now()
    return struct.pack('<BH7BH', 0x91, now.year, now.month-1, now.day, now.hour,
                       now.minute, now.second, (now.weekday()+1)%7, 0xc0+mode, crc&65535)


async def send(args):
    modes = {1056:1, 30000:2, 3616:4}
    frames = [path.read_bytes() for path in args.file]
    if any(len(raw) not in modes for raw in frames):
        raise ValueError('Invalid calendar or full-screen image length')
    device = await BleakScanner.find_device_by_filter(
        lambda d, a: a.local_name==args.name and uuid(0) in a.service_uuids, timeout=12)
    if not device:
        raise RuntimeError('Target not advertising')
    async with BleakClient(device, timeout=16, winrt={'use_cached_services':False}) as c:
        service = c.services.get_service(uuid(0))
        assert service and all(service.get_characteristic(uuid(i)) for i in (1,2,4))
        size = min(args.chunk, c.mtu_size-5, 178)
        assert size > 0
        print('Connected',args.name,'MTU',c.mtu_size,'payload',size,flush=True)

        async def write_ack(index, data, expected):
            await c.write_gatt_char(uuid(index),data,response=True)
            for _ in range(10):
                await asyncio.sleep(.15)
                got = bytes(await c.read_gatt_char(uuid(2),use_cached=False))
                if got == expected: return True
                if index == 4 and got == b'BUSY'+bytes(8): return False
            raise ValueError(f'FF02 {got.hex()} expected {expected.hex()}')

        for raw in frames:
            mode = modes[len(raw)]
            crc = zlib.crc32(raw)
            header = struct.pack('<2s2sBBHI', b'\xff\xff', b'H4', 1, mode, len(raw), crc)
            start = monotonic()
            waited = False
            while not await write_ack(4,header,header):
                if not waited:
                    print('Waiting for the preceding refresh',flush=True)
                    waited = True
                if monotonic()-start > 65:
                    raise TimeoutError('Screen busy')
                await asyncio.sleep(1.5)
            for off in range(0,len(raw),size):
                pkt = bytearray(struct.pack('<H',off)+raw[off:off+size])
                if args.corrupt and not off: pkt[2]^=1
                await c.write_gatt_char(uuid(4),pkt,response=True)
                if args.interrupt:
                    print('Disconnect before commit')
                    return
            time = stamp(mode,crc)
            expected = bytes(12) if args.corrupt else time
            await write_ack(1,time,expected)
            print('Corruption rejected' if args.corrupt else 'Frame accepted',len(raw),
                  'bytes, CRC32 %08X in %.1f seconds' % (crc,monotonic()-start),flush=True)
        if args.hold:
            await asyncio.sleep(args.hold)
            assert c.is_connected and bytes(await c.read_gatt_char(uuid(2),use_cached=False)) == expected
            print('Same connection confirmed after',args.hold,'idle seconds')


if __name__=='__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('name')
    parser.add_argument('file', type=Path, nargs='+')
    parser.add_argument('--hold', type=int, default=0, help='Check that the same connection stays open after sending')
    parser.add_argument('--chunk', type=int, default=178)
    fault = parser.add_mutually_exclusive_group()
    fault.add_argument('--interrupt', action='store_true')
    fault.add_argument('--corrupt', action='store_true')
    asyncio.run(send(parser.parse_args()))
