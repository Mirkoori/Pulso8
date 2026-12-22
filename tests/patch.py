import pathlib, asyncio
from playwright.async_api import async_playwright
async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
        pg = await b.new_page(viewport={'width':1440,'height':900}); errs=[]
        pg.on('pageerror', lambda e: errs.append(str(e)))
        await pg.goto(pathlib.Path('dist/PULSO-8.html').resolve().as_uri())
        async def drag(a,c):
            x=await pg.locator(f'[data-j={a}]').bounding_box(); y=await pg.locator(f'[data-j={c}]').bounding_box()
            await pg.mouse.move(x['x']+x['width']/2,x['y']+x['height']/2); await pg.mouse.down()
            await pg.mouse.move(y['x']+y['width']/2,y['y']+y['height']/2,steps=8); await pg.mouse.up()
        get="JSON.stringify(S.patch)"
        await drag('o8','i8'); await drag('o7','i3'); print('dopo trascinamento', await pg.evaluate(get))
        await pg.click('[data-j=o3]'); await pg.click('[data-j=i12]'); print('due clic', await pg.evaluate(get))
        await pg.click('[data-j=i3]'); print('clic su ingresso occupato', await pg.evaluate(get))
        await pg.click('#run'); await pg.wait_for_timeout(800)
        await pg.screenshot(path='tests/ui.png')
        await pg.click('#unplug'); print('stacca tutti', await pg.evaluate(get))
        await pg.select_option('#preset','Patch: melodia nel filtro'); await pg.wait_for_timeout(500); print('preset', await pg.evaluate(get))
        await drag('o1','i2'); await pg.screenshot(path='tests/ui2.png')
        print('errori', errs); await b.close()
asyncio.run(main())
