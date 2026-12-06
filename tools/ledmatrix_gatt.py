import asyncio
from bleak import BleakClient
async def m():
    async with BleakClient("82:08:82:BD:8F:E1",timeout=15) as c:
        for s in c.services:
            print("S",s.uuid)
            for ch in s.characteristics:
                print("  C",ch.uuid,ch.properties)
asyncio.run(m())
