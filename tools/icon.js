// Makes the icon's files from icon/icon.svg. Needs Playwright with Chromium, and ImageMagick:
//   node tools/icon.js
const { chromium } = require('playwright'), fs = require('fs'), os = require('os'), path = require('path'), { execFileSync } = require('child_process')
const root = path.dirname(__dirname), svg = fs.readFileSync(path.join(root, 'icon/icon.svg'), 'utf8')
const small = svg.replace('viewBox="0 0 512 512"', 'viewBox="58 74 396 396"').replace('<rect id="back" width="512" height="512"', '<rect id="back" x="58" y="74" width="396" height="396"')
// Android cuts the icon out itself, and only the middle two thirds are sure to be seen
const front = svg.replace(/ <rect id="back".*\n/, '').replace('viewBox="0 0 512 512"', 'viewBox="-116 -122 744 744"')

async function main() {
    const browser = await chromium.launch(), page = await browser.newPage(), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'icon'))
    const draw = async (what, size, to) => {
        await page.setViewportSize({ width: size, height: size })
        await page.setContent(`<body style="margin:0"><img style="display:block" width="${size}" src="data:image/svg+xml;base64,${Buffer.from(what).toString('base64')}">`)
        await page.screenshot({ path: to, omitBackground: true })
        return to
    }
    const sizes = []
    for (const n of [16, 24, 32, 48, 64, 128, 256]) sizes.push(await draw(n <= 32 ? small : svg, n, path.join(dir, n + '.png')))
    execFileSync('convert', [...sizes, path.join(root, 'icon/icon.ico')])
    await draw(svg, 256, path.join(root, 'icon/icon.png'))
    const android = path.join(root, 'android/app/src/main/res/drawable-nodpi')
    fs.mkdirSync(android, { recursive: true })
    await draw(front, 432, path.join(android, 'icon_front.png'))
    // for the window: 64 x 64 in 24 colours, a letter for each
    const bits = execFileSync('convert', [sizes[4], '-channel', 'A', '-threshold', '50%', '+channel', '-background', 'none', '+dither', '-colors', '24', '-depth', '8', 'rgba:-'])
    const colours = []
    let rows = ''
    for (let y = 0; y < 64; y++) {
        let row = ''
        for (let x = 0; x < 64; x++) {
            const [r, g, b, a] = bits.subarray((y * 64 + x) * 4), c = a < 128 ? '0x00000000' : '0xFF' + [r, g, b].map(v => v.toString(16).padStart(2, '0')).join('').toUpperCase()
            if (!colours.includes(c)) colours.push(c)
            row += String.fromCharCode(97 + colours.indexOf(c))
        }
        rows += `    "${row}"\n`
    }
    if (colours.length > 26) throw new Error(colours.length + ' colours')
    let list = ''
    for (let i = 0; i < colours.length; i += 8) list += '    ' + colours.slice(i, i + 8).join(', ') + ',\n'
    fs.writeFileSync(path.join(root, 'port/icon.h'), `/* icon.h - the window's icon, made by tools/icon.js: ARGB colours a, b and so on, and 64 rows of 64 */\n`
        + `static const uint32_t icon_colours[] = {\n${list}};\nstatic const char icon_pixels[] =\n${rows.trimEnd()};\n`)
    fs.rmSync(dir, { recursive: true })
    await browser.close()
}
main()
