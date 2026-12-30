// Optional browser check. Run against a local launcher or exported player URL.
// Usage: node tests/solo/decal-smoke.cjs http://127.0.0.1:54614/ [rogues|squads]
const assert = require('node:assert/strict');
const {chromium} = require('playwright');

async function run(url, mode = 'rogues') {
  assert(url, 'Expected a browser game URL');
  assert(['rogues', 'squads'].includes(mode));
  const browser = await chromium.launch({
    executablePath: process.env.CHROMIUM_PATH || undefined,
    args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader']
  });
  try {
    const page = await browser.newPage({viewport: {width: 960, height: 540}});
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    await page.goto(url);
    await page.click('#' + mode);
    await page.click('#start');
    await page.waitForSelector('#hud', {timeout: 60000});
    await page.evaluate(() => {
      // Emscripten's immediate mode packs attributes in the order received.
      // Inspect each draw before it disappears, including CPU combat off screen.
      const flush = GLImmediate.flush;
      const result = window.decalCheck = {batches: 0, stains: 0, invalid: null};
      GLImmediate.flush = function(...args) {
        if (this.mode === 7) { // GL_QUADS
          const [positions, , colors, uvs] = this.rendererComponents;
          if (colors && uvs) {
            result.batches++;
            // Only the ground stain uses this blend with per-vertex colors.
            // Bullet holes alone must not satisfy the blood regression check.
            if (GLctx.getParameter(GLctx.BLEND_SRC_RGB) === GLctx.ZERO &&
                GLctx.getParameter(GLctx.BLEND_DST_RGB) === GLctx.ONE_MINUS_SRC_COLOR)
              result.stains++;
            if (positions % 4 || colors !== positions || uvs !== positions || this.lastVertex !== positions)
              result.invalid = {positions, colors, uvs, vertices: this.lastVertex};
          }
        }
        return flush.apply(this, args);
      };
    });
    await page.waitForFunction(() => decalCheck.invalid || decalCheck.stains >= 20, null, {timeout: 90000});
    const {invalid, batches, stains} = await page.evaluate(() => window.decalCheck);
    assert.deepEqual(errors, []);
    assert.equal(invalid, null, 'Malformed colored quad batch: ' + JSON.stringify(invalid));
    console.log('PASS', mode, batches, 'complete colored quad batches including', stains, 'blood stain batches');
  } finally {
    await browser.close();
  }
}

run(process.argv[2], process.argv[3]).catch(error => { console.error(error); process.exitCode = 1; });
