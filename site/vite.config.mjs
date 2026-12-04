import { defineConfig, loadEnv } from 'vite'
import { lookup }        from 'dns/promises'
import { execSync, spawn } from 'child_process'
import { readFileSync }    from 'fs'
import { fileURLToPath }   from 'url'
import { dirname, join }   from 'path'
import preact              from '@preact/preset-vite'
import viteCompression     from 'vite-plugin-compression'
import { viteStaticCopy }  from 'vite-plugin-static-copy'

const __dirname = dirname(fileURLToPath(import.meta.url));
const siteDir   = __dirname;
const rootDir   = join(__dirname, '..');

// Read firmware build timestamp from the header file so the dev banner
// can compare it to what's currently running on the device.
let firmwareBuildTimestamp = 'unknown';
try {
    const header = readFileSync(join(rootDir, 'include/build_timestamp.h'), 'utf-8');
    const match  = header.match(/BUILD_TIMESTAMP\s+"([^"]+)"/);
    if (match) firmwareBuildTimestamp = match[1];
} catch (_) {}

// Inject current git state so the banner can warn about uncommitted changes.
let gitHash = 'unknown';
let gitDirty = false;
try {
    gitHash  = execSync('git rev-parse --short HEAD', { cwd: rootDir, encoding: 'utf-8' }).trim();
    gitDirty = execSync('git status --porcelain',     { cwd: rootDir, encoding: 'utf-8' }).trim().length > 0;
} catch (_) {}

// Web UI build time, in the same "Mon DD YYYY HH:MM:SS" format as BUILD_TIMESTAMP.
const uiBuildTimestamp = new Date()
    .toLocaleString('en-US', { month: 'short', day: '2-digit', year: 'numeric',
                               hour: '2-digit', minute: '2-digit', second: '2-digit', hour12: false })
    .replaceAll(',', '');

// Dev-only API plugin — exposes POST /__dev/build and /__dev/upload so the
// DevBanner can trigger builds and firmware uploads directly from the browser.
const devApiPlugin = () => ({
    name: 'dev-api',
    configureServer(server) {
        const addCmd = (route, cwd, file, args) => {
            server.middlewares.use(route, (req, res) => {
                if (req.method !== 'POST') { res.statusCode = 405; res.end(); return; }
                // A custom header forces a CORS preflight, so another site open in the browser
                // can't trigger a build/upload with a plain cross-origin POST (CSRF).
                if (req.headers['x-nightdriver-dev'] !== '1') { res.statusCode = 403; res.end('Missing X-NightDriver-Dev header'); return; }
                res.setHeader('Content-Type', 'text/plain; charset=utf-8');
                res.setHeader('Cache-Control', 'no-cache');
                const proc = spawn(file, args, { cwd, shell: true });
                proc.stdout.on('data', d => res.write(d));
                proc.stderr.on('data', d => res.write(d));
                proc.on('close',  code => { res.write(`\n__EXIT_${code}__\n`); res.end(); });
                proc.on('error',  err  => { res.write(`\nFailed to start: ${err.message}\n__EXIT_1__\n`); res.end(); });
            });
        };
        addCmd('/__dev/build',  siteDir, 'npm', ['run', 'build']);
        addCmd('/__dev/upload', rootDir, 'pio', ['run', '-e', 'mesmerizer', '--target', 'upload']);
    },
});

// Dev server only: resolve the board's name to an IPv4 address once, at startup. macOS also
// asks for an IPv6 (AAAA) record for .local names; the ESP32 never answers it, so every lookup
// the browser makes would stall ~5 s before falling back to IPv4. Falls back to the name itself.
const resolveDeviceAddress = async mode => {
    const name = loadEnv(mode, siteDir, 'VITE_').VITE_DEVICE_IP || 'mesmerizer.local';
    if (/^[\d.]+$/.test(name)) return name;
    try {
        const { address } = await lookup(name, { family: 4 });
        console.log(`  device: ${name} -> ${address}`);
        return address;
    } catch (err) {
        console.warn(`  device: could not resolve ${name} (${err.code}); the UI will use the name`);
        return name;
    }
};

export default defineConfig(async ({ command, mode }) => ({
    define: {
        __DEV_DEVICE_ADDRESS__:   JSON.stringify(command === 'serve' ? await resolveDeviceAddress(mode) : ''),
        __LOCAL_FIRMWARE_BUILD__: JSON.stringify(firmwareBuildTimestamp),
        __GIT_HASH__:             JSON.stringify(gitHash),
        __GIT_DIRTY__:            JSON.stringify(gitDirty),
        __UI_BUILD__:             JSON.stringify(uiBuildTimestamp),
    },
    root: 'src',
    envDir: '.',   // read .env.local from site/, not site/src/
    plugins: [
        preact(),
        devApiPlugin(),
        viteStaticCopy({
            targets: [{ src: '../../assets/favicon.ico', dest: '' }]
        }),
        // The device serves the .gz files; skip compression for `npm run local` so preview can serve plain files.
        ...(process.env.NO_GZIP ? [] : [viteCompression({
            filter:           /\.(js|mjs|json|css|html|ico)$/i,
            deleteOriginFile: true,
            threshold:        0,
        })]),
    ],
    // /__dev/build and /__dev/upload spawn shell commands: never expose them to the network.
    server: { port: 9000, host: 'localhost' },
    build: {
        outDir: '../dist',
        rollupOptions: {
            output: {
                entryFileNames: '[name].js',
                chunkFileNames: '[name].js',
                assetFileNames: '[name].[ext]',
                format: 'iife',
            },
        },
    },
}))
