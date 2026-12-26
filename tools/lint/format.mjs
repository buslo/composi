// Runs clang-format on all code, on macOS and on Windows:
//   node tools/lint/format.mjs --check   shows the wrong places, and changes nothing
//   node tools/lint/format.mjs --fix     fixes the line breaks and the format until nothing changes, then shows the other problems
import { spawn, spawnSync } from 'node:child_process';
import { availableParallelism } from 'node:os';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../..', import.meta.url));
const isWindows = process.platform === 'win32';
const lint = `${root}/build/debug/tools/lint/composi_lint${isWindows ? '.exe' : ''}`;

/// The output of a command, or nothing if it does not work.
function outputOf(command, args) {
    const result = spawnSync(command, args, { cwd: root, encoding: 'utf8', maxBuffer: 1 << 28 });
    return result.status === 0 ? result.stdout : undefined;
}

const clangFormat = (process.platform === 'darwin' && outputOf('xcrun', ['-f', 'clang-format'])?.trim()) || 'clang-format';

function files() {
    const patterns = ['packages', 'examples', 'benchmarks', 'tools/lint/src', 'tools/lint/test']
        .flatMap((folder) => [`${folder}/*.[ch]pp`, `${folder}/*.mm`]);
    const listed = outputOf('git', ['ls-files', '-z', '--cached', '--others', '--exclude-standard', '--deduplicate', '--', ...patterns]);
    if (listed === undefined) {
        throw new Error('git cannot list the files');
    }
    return listed.split('\0').filter(Boolean);
}

/// Runs clang-format on groups of files at the same time. Returns false if one of them fails.
async function format(...options) {
    const all = files();
    let isGood = true;
    const work = async () => {
        while (all.length > 0) {
            const code = await new Promise((resolve) => {
                spawn(clangFormat, [...options, ...all.splice(0, 20)], { cwd: root, stdio: 'inherit' })
                    .on('error', (problem) => {
                        console.error(`${clangFormat}: ${problem.message}`);
                        resolve(1);
                    })
                    .on('close', resolve);
            });
            isGood &&= code === 0;
        }
    };
    await Promise.all(Array.from({ length: Math.min(8, availableParallelism()) }, work));
    return isGood;
}

async function fix() {
    if (!await format('-i')) { // first, because an open body makes its line shorter
        return false;
    }
    for (let round = 0; round < 16; ++round) {
        const result = spawnSync(lint, ['--fix'], { cwd: root, encoding: 'utf8', maxBuffer: 1 << 28 });
        if (result.error) {
            throw result.error;
        }
        if (!await format('-i')) {
            return false;
        }
        if (!result.stdout.includes('Run clang-format now')) {
            break;
        }
    }
    return spawnSync(lint, [], { cwd: root, stdio: 'inherit' }).status === 0;
}

const mode = process.argv[2];
if (mode !== '--check' && mode !== '--fix') {
    console.error('Use --check or --fix.');
    process.exit(2);
}
process.exitCode = await (mode === '--fix' ? fix() : format('--dry-run', '-Werror')) ? 0 : 1;
