import pathlib, asyncio
from playwright.async_api import async_playwright
async def main():
    async with async_playwright() as p:
        b=await p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required','--use-fake-ui-for-media-stream','--use-fake-device-for-media-stream'])
        pg=await b.new_page(viewport={'width':1440,'height':900});errs=[]
        pg.on('pageerror',lambda e:errs.append(str(e)));pg.on('dialog',lambda d:(errs.append(d.message),asyncio.ensure_future(d.dismiss())))
        await pg.goto(pathlib.Path('dist/PULSO-8.html').resolve().as_uri())
        await pg.click('#live');await pg.wait_for_timeout(800)
        print('ingresso attivo',await pg.evaluate("$('live').classList.contains('on') && !$('dev').hidden"))
        await pg.click('#run');await pg.wait_for_timeout(500)
        print('trigger disabilitato in run',await pg.is_disabled('#trig'))
        await pg.screenshot(path='tests/ui.png');print('errori',errs);await b.close()
asyncio.run(main())
