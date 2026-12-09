#!/usr/bin/env python3
"""Measure the execution-context check of `koichiro --safety` on the FreeRTOS kernel against a
ground truth koichiro has no part in.

FreeRTOS divides its API by where it may be called from: the functions whose names end in
`FromISR` may be called from an interrupt service routine, and the others may not, because
they enter a critical section the way a task does, yield, or use the heap - operations of the
port layer that are for tasks only. This script asks koichiro, for every function the kernel
exports, whether it may run in an interrupt, with the port layer declared by contracts, and
compares each verdict with what the compiler's own call graph says (gcc -fcallgraph-info at
-O0): a function may run in an interrupt exactly when its call closure contains none of the
port operations that are for tasks only.

One run on the source as released, then a seeded-fault run: one function at a time, among
those the interrupt-safe functions run, is given a call that enters a critical section the
task way, or yields, and every exported function is checked again. A verdict is wrong when koichiro accepts a function whose closure
reaches a task-only operation, or reports a violation in one whose closure does not.

Usage:  python3 demo/freertos/evaluate.py --kernel=PATH [--koichiro=./koichiro] [--mutants=20]
PATH is a checkout of https://github.com/FreeRTOS/FreeRTOS-Kernel (MIT; the numbers in
README.md are for tag V11.1.0). The kernel is built with its own
examples/template_configuration/FreeRTOSConfig.h and the headers of its POSIX port. Needs
gcc 10 or later. Work files go to tmp/freertos-eval.
"""
import argparse, collections, json, os, re, shutil, subprocess, sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
parser = argparse.ArgumentParser()
parser.add_argument('--kernel', required=True)
parser.add_argument('--koichiro', default=os.path.join(REPO, 'koichiro'))
parser.add_argument('--mutants', type=int, default=20)
parser.add_argument('--detail', action='store_true', help='list every verdict that differs or is undecided')
args = parser.parse_args()
SRC = os.path.abspath(args.kernel)
KOICHIRO = os.path.abspath(args.koichiro)
WORK = os.path.join(REPO, 'tmp', 'freertos-eval')
UNITS = ('tasks', 'queue', 'timers', 'event_groups', 'stream_buffer', 'list')
INCLUDES = ['include', 'portable/ThirdParty/GCC/Posix', 'portable/ThirdParty/GCC/Posix/utils',
            'examples/template_configuration']

# The port layer and the C library, as the integrator declares them. `TASK_ONLY` is the
# FreeRTOS rule this measurement is about: these may not be reached from an interrupt.
TASK_ONLY = {
    'vPortEnterCritical': [], 'vPortExitCritical': [],      # taskENTER_CRITICAL / taskEXIT_CRITICAL
    'vPortYield': ['block'],                                # portYIELD_WITHIN_API
    'pvPortMalloc': ['heap_allocate'], 'vPortFree': [],     # the heap
    'xPortStartScheduler': [], 'vPortEndScheduler': [],     # starting and stopping the scheduler
    'pxPortInitialiseStack': [], 'vPortThreadDying': [], 'vPortCancelThread': [],
    'vApplicationGetIdleTaskMemory': [], 'vApplicationGetTimerTaskMemory': [],
    'vApplicationStackOverflowHook': [],
}
ANYWHERE = ('xPortSetInterruptMask', 'vPortClearInterruptMask',   # the FROM_ISR interrupt mask
            'vPortDisableInterrupts', 'vPortEnableInterrupts',
            'memcpy', 'memset', 'strlen', 'strcpy', 'strncpy', 'memcmp')
CONTEXTS = {"thread": {"forbid": []}, "interrupt": {"forbid": ["heap_allocate", "block", "wait"]}}


def integration_contracts(called):
    fns = []
    for name in sorted(called):
        if name in TASK_ONLY:
            fns.append({"symbol": "c:@F@" + name, "effects": TASK_ONLY[name], "contexts": ["thread"],
                        "assumption": "freertos.port.task-only"})
        elif name in ANYWHERE:
            fns.append({"symbol": "c:@F@" + name, "effects": [], "contexts": ["thread", "interrupt"],
                        "assumption": "freertos.port.any-context"})
    return {"schemaVersion": 1, "kind": "contracts", "id": "freertos.integration", "version": "1",
            "functions": fns}


def gcc_args(directory):
    return ['-I' + os.path.join(directory, i) for i in INCLUDES]


def call_graph(directory):
    """Nodes and edges from the compiler, and the line each function is defined at."""
    nodes, edges, starts = set(), {}, []
    for unit in UNITS:
        r = subprocess.run(['gcc', '-c', '-O0', *gcc_args(directory), '-fcallgraph-info',
                            os.path.join(directory, unit + '.c'),
                            '-o', os.path.join(directory, unit + '.o')], capture_output=True, text=True)
        if r.returncode != 0: sys.exit('gcc failed: ' + r.stderr[:500])
        for line in open(os.path.join(directory, unit + '.ci')):
            m = re.match(r'node: \{ title: "([^"]+)" label: "[^"\\]*\\n([^"]*?):(\d+):\d+"', line)
            if m:
                nodes.add(m.group(1))
                # a function defined in this unit (one that is only declared is drawn as an ellipse)
                if 'ellipse' not in line and os.path.basename(m.group(2)) == unit + '.c':
                    starts.append((unit, m.group(1), int(m.group(3))))
            m = re.match(r'edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"', line)
            if m: edges.setdefault(m.group(1), set()).add(m.group(2))
    return nodes, edges, starts


def closure(edges, start):
    seen, stack = set(), [start]
    while stack:
        for t in edges.get(stack.pop(), ()):
            if t not in seen:
                seen.add(t); stack.append(t)
    return seen


def ground_truth(directory):
    """Per exported kernel function: does its closure reach a task-only port operation?"""
    nodes, edges, starts = call_graph(directory)
    defined = {name: unit for unit, name, _ in starts}
    truth, called = {}, set()
    for n in sorted(nodes):
        if n not in defined: called.add(n)                       # no body in the kernel sources
    for n in sorted(defined):
        if ':' in n: continue                                    # static: not an entry point
        c = closure(edges, n)
        truth[n] = {'unit': defined[n], 'task_only': sorted(m for m in c if m in TASK_ONLY)}
    return truth, called, starts


def copy_sources(directory):
    if os.path.isdir(directory): shutil.rmtree(directory)
    os.makedirs(directory)
    for unit in UNITS: shutil.copy(os.path.join(SRC, unit + '.c'), directory)
    for inc in INCLUDES:
        shutil.copytree(os.path.join(SRC, inc), os.path.join(directory, inc), dirs_exist_ok=True)


def run_koichiro(directory, truth, called):
    contracts = integration_contracts(called)
    json.dump(contracts, open(os.path.join(directory, 'integration.contracts.json'), 'w'), indent=1)
    checks = [{"file": truth[f]['unit'] + '.c', "function": f, "profile": "isr"} for f in sorted(truth)]
    project = {"schemaVersion": 1, "kind": "project", "id": "freertos-kernel",
               "sources": [u + '.c' for u in UNITS],
               "clangArgs": [a for i in INCLUDES for a in ('-I', i)],
               "contracts": ["integration.contracts.json"],
               "acceptedAssumptions": sorted({f['assumption'] for f in contracts['functions']}),
               "contexts": CONTEXTS, "profiles": {"isr": {"context": "interrupt"}},
               "checks": checks}
    path = os.path.join(directory, 'project.json')
    json.dump(project, open(path, 'w'), indent=1)
    r = subprocess.run([KOICHIRO, '--format=json', '--safety=' + path], capture_output=True, text=True)
    result = json.loads(r.stdout)
    if 'obligations' not in result or not result['obligations']:
        sys.exit('koichiro refused the input: ' + json.dumps(result.get('findings', [])[:3], indent=1))
    return result


def score(result, truth):
    c = collections.Counter()
    for o in result['obligations']:
        violates = bool(truth[o['function']]['task_only'])
        status = o['status']
        if violates and status == 'violation': c['violation found'] += 1
        elif violates and status in ('verified', 'conditional'): c['WRONG: violation accepted'] += 1
        elif violates: c['undecided'] += 1
        elif status == 'violation': c['WRONG: violation reported where there is none'] += 1
        elif status in ('verified', 'conditional'): c['accepted'] += 1
        else: c['undecided'] += 1
    return c


def released():
    directory = os.path.join(WORK, 'released')
    copy_sources(directory)
    truth, called, _ = ground_truth(directory)
    result = run_koichiro(directory, truth, called)
    c = score(result, truth)
    print('released               %3d functions: %s' % (len(truth), dict(c)))
    # the naming rule against the ground truth and against koichiro
    status = {o['function']: o['status'] for o in result['obligations']}
    isr = sorted(f for f in truth if f.endswith('FromISR'))
    print('  ...FromISR functions: %d, of which the call graph finds a task-only operation in %d '
          'and koichiro accepts %d' % (len(isr), sum(bool(truth[f]['task_only']) for f in isr),
                                    sum(status[f] in ('verified', 'conditional') for f in isr)))
    if args.detail:
        codes = collections.Counter()
        for o in result['obligations']:
            want = 'violation' if truth[o['function']]['task_only'] else 'accept'
            got = o['status']
            if (want == 'violation') != (got == 'violation') or got == 'unverified':
                print('   ', o['function'], 'truth:', want, truth[o['function']]['task_only'][:3],
                      'koichiro:', got, sorted({f['code'] for f in o['findings']}))
                for f in o['findings'][:2]: print('       ', f['code'], f['message'][:150])
            for f in o['findings']: codes[f['code']] += 1
        print('  finding codes:', dict(codes))
    return c


SEEDS = {'critical': '    vPortEnterCritical(); vPortExitCritical();   /* seeded fault */',
         'yield': '    vPortYield();   /* seeded fault */'}


def seeded(count):
    """One function at a time, among those an interrupt-safe function runs, is given a
    task-only operation. The ground truth is taken again from the compiler for each seeded
    source."""
    base = os.path.join(WORK, 'released')
    before, _, starts = ground_truth(base)
    _, edges, _ = call_graph(base)
    # where a fault matters: the functions that are safe for an interrupt as released, and
    # everything they call
    reach = set()
    for f in before:
        if not before[f]['task_only']: reach |= {f} | closure(edges, f)
    candidates = [(unit, name, line) for unit, name, line in starts if name in reach]
    picked = candidates[::max(1, len(candidates) // count)][:count]
    total = collections.Counter()
    became = 0
    for unit, name, line in picked:
        for kind, text in SEEDS.items():
            directory = os.path.join(WORK, 'seeded', kind + '_' + name.split(':')[-1])
            copy_sources(directory)
            path = os.path.join(directory, unit + '.c')
            src = open(path).read().split('\n')
            i = line - 1
            while not src[i].rstrip().endswith('{'): i += 1       # the line that opens the body
            src.insert(i + 1, text)
            open(path, 'w').write('\n'.join(src))
            truth, called, _ = ground_truth(directory)
            became += sum(1 for f in truth if truth[f]['task_only'] and not before[f]['task_only'])
            result = run_koichiro(directory, truth, called)
            total.update(score(result, truth))
    print('seeded                 %3d faults, %d verdicts: %s' % (
        len(picked) * len(SEEDS), sum(total.values()), dict(total)))
    print('  functions the faults made unsafe for an interrupt, over all runs: %d' % became)
    return total


def main():
    if not os.path.exists(os.path.join(SRC, 'tasks.c')): sys.exit('not a FreeRTOS-Kernel checkout: ' + SRC)
    shutil.rmtree(WORK, ignore_errors=True)
    total = collections.Counter()
    total += released()
    total += seeded(args.mutants)
    wrong = sum(v for k, v in total.items() if k.startswith('WRONG'))
    print('\ntotal: %d verdicts, %d wrong, %d undecided' % (sum(total.values()), wrong, total['undecided']))
    sys.exit(1 if wrong else 0)


if __name__ == '__main__':
    main()
