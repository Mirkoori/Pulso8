import pathlib, asyncio
from playwright.async_api import async_playwright
async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
        pg = await b.new_page(viewport={'width':1440,'height':900}); errs=[]
        pg.on('pageerror', lambda e: errs.append(str(e))); pg.on('console', lambda m: errs.append(m.text) if m.type=='error' else None)
        await pg.goto(pathlib.Path('dist/PULSO-8.html').resolve().as_uri())
        await pg.click('#run'); await pg.wait_for_timeout(1200)
        js = "async()=>{let pk=0;const b=new Float32Array(4096);for(let i=0;i<20;i++){window.p8.an.getFloatTimeDomainData(b);for(const v of b)pk=Math.max(pk,Math.abs(v));await new Promise(r=>setTimeout(r,60))}return pk}"
        for n in ['Kick','Basso','Web: filtro percussivo','Web: FM Toys','Web: hi-hat variabili','Web: talking drum','Web: ritmo che cambia']:
            await pg.select_option('#preset', n); await pg.wait_for_timeout(300)
            print(n, round(await pg.evaluate(js),3))
        await pg.screenshot(path='tests/ui.png', full_page=True)
        await pg.click('#run'); await pg.wait_for_timeout(2500)
        print('dopo stop', await pg.evaluate(js))
        print('errori', errs)
        await b.close()
asyncio.run(main())
