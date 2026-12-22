import pathlib, asyncio
from playwright.async_api import async_playwright
MOCK="""window.IN={onmidimessage:null};navigator.requestMIDIAccess=async()=>({inputs:new Map([['a',IN]])});
window.mid=(...d)=>IN.onmidimessage({data:d});"""
async def main():
    async with async_playwright() as p:
        b=await p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
        pg=await b.new_page(viewport={'width':1440,'height':900});errs=[]
        pg.on('pageerror',lambda e:errs.append(str(e)));await pg.add_init_script(MOCK)
        await pg.goto(pathlib.Path('dist/PULSO-8.html').resolve().as_uri())
        ev=pg.evaluate
        async def learn(sel,*msg):
            await pg.click(sel);await ev(f"mid({','.join(map(str,msg))})")
        await pg.click('#midi')
        before=await ev("JSON.stringify(S.p)")
        await learn('[data-m=p13] .dial',0xB0,74,64)          # cutoff
        await learn('[data-m=s15] button:nth-child(2)',0xB0,20,0)
        await learn('#run',0x90,36,100)
        await pg.screenshot(path='tests/ui.png')
        print('learn non aziona i controlli', before==await ev("JSON.stringify(S.p)"))
        print('mappa',await ev('JSON.stringify(map)'));await pg.keyboard.press('Escape')
        await ev("mid(0xB0,74,127)");print('cutoff CC127',round(await ev("S.p[13]")))
        await ev("mid(0xB0,20,127)");print('modo filtro',await ev("S.p[15]"))
        await ev("mid(0x90,36,100)");await pg.wait_for_timeout(500);print('run da nota',await ev("running"))
        await ev("mid(0x80,36,0)");await ev("mid(0x90,36,100)");await pg.wait_for_timeout(500);print('stop da nota',not await ev("running"))
        await pg.reload();await ev("mid(0xB0,74,0)");print('dopo ricarica',round(await ev("S.p[13]")))
        print('errori',errs);await b.close()
asyncio.run(main())
