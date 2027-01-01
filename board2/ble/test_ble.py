"""Test the same 12-byte GATT transaction as the local web page."""
import asyncio,sys,datetime,os
from bleak import BleakScanner, BleakClient
def uuid(x):return f'0000ff0{x}-0000-1000-8000-00805f9b34fb'
async def run():
    name='HM42-'+os.environ.get('HM42_DEVICE_ID','CLOCK').upper()
    d=await BleakScanner.find_device_by_filter(lambda d,a: a.local_name==name and uuid(0) in a.service_uuids,timeout=12)
    if not d:raise SystemExit(name+' not seen')
    print('Discovered',d)
    if '--scan' in sys.argv:return
    async with BleakClient(d,timeout=16,winrt={'use_cached_services':False}) as c:
        assert c.services.get_service(uuid(0))
        print('HM42 service connected')
        async def send(data):
            await c.write_gatt_char(uuid(1),data,response=True)
            for i in range(15):
                await asyncio.sleep(.1)
                value=bytes(await c.read_gatt_char(uuid(2),use_cached=False))
                if value==data or value==bytes(12) and data[4]==0:return value
            raise ValueError(value.hex())
        if '--negative' in sys.argv:
            bad=bytes([145,235,7,0,0,1,2,3,5,0,0,0])
            assert await send(bad)==bytes(12)
            print('Invalid date rejected')
        now=datetime.datetime.now()
        data=bytes([145,now.year&255,now.year>>8,now.month-1,now.day,now.hour,now.minute,now.second,(now.weekday()+1)%7,0,0,0])
        assert await send(data)==data
        print('Verified',now,data.hex())
asyncio.run(run())
