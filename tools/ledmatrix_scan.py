import asyncio
from bleak import BleakScanner
async def m():
    d=await BleakScanner.discover(timeout=10,return_adv=True)
    for a,(dev,adv) in sorted(d.items(),key=lambda x:-x[1][1].rssi):
        print(a,adv.rssi,repr(dev.name or adv.local_name),[u[:8] for u in adv.service_uuids],{k:v.hex()[:12] for k,v in adv.manufacturer_data.items()})
asyncio.run(m())
