#!/usr/bin/env python3
"""FFXIII-2: runs the jobs Claude leaves in out/watch/job.json (PC work) and out/watch/console.json (the Switch), one at a
time in each, on this PC (the build tools and the home
network are only reachable from here). Start it with tools/ffxiii2_watch.cmd; close the window or create out/watch/stop to end it.
It ends by itself after 6 hours without a job.

job.json: {"id": "b1", "steps": [["tools/build_switch.bat"], ["out/console/repo/tools/switch_remote/switch.py", "status"]]}
A step is a .py or .bat file inside this repository's tools or out/console/repo/tools, with its arguments: nothing else runs.
The output goes to out/watch/<id>.log; the last line is "JOB DONE <exit code>". A failed step ends the job.
"""
import json
import os
import re
import subprocess
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
WATCH = os.path.join(ROOT, 'out', 'watch')
ALLOWED = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'out', 'console', 'repo', 'tools')]
IDLE_S = 6 * 3600


def command(step):
    path = os.path.realpath(os.path.join(ROOT, step[0]))
    inside = any(os.path.normcase(path).startswith(os.path.normcase(a) + os.sep) for a in ALLOWED)
    kind = os.path.splitext(path)[1].lower()
    if not inside or kind not in ('.py', '.bat') or not os.path.isfile(path):
        raise ValueError(f'not a tool of this repository: {step[0]}')
    args = [str(a) for a in step[1:]]
    if kind == '.py':
        return [sys.executable, '-u', path] + args
    if any(re.search(r'[&|<>^%"]', a) for a in args):
        raise ValueError(f'characters cmd.exe would interpret in {args}')
    return [path] + args


def run(job):
    if not re.fullmatch(r'[A-Za-z0-9_-]+', job['id']):
        raise ValueError('bad job id')
    env = dict(os.environ, PYTHONIOENCODING='utf-8',
               FFXIII2_SWITCH_CONFIG=os.path.join(ROOT, '..', 'Works', 'switch_test_config.json'))
    code = 0
    with open(os.path.join(WATCH, job['id'] + '.log'), 'w', encoding='utf-8') as log:
        for step in job['steps']:
            print(time.strftime('%H:%M:%S'), *step, flush=True)
            log.write(f"== {time.strftime('%H:%M:%S')} {' '.join(map(str, step))}\n")
            log.flush()
            try:
                code = subprocess.run(command(step), cwd=ROOT, env=env, stdin=subprocess.DEVNULL, stdout=log,
                                      stderr=subprocess.STDOUT, timeout=job.get('timeout_s', 4 * 3600)).returncode
            except (ValueError, OSError, subprocess.TimeoutExpired) as error:
                log.write(f'{error}\n')
                code = 99
            if code:
                break
        log.write(f'JOB DONE {code}\n')


def lane(name, last):
    job_file, stop = os.path.join(WATCH, name + '.json'), os.path.join(WATCH, 'stop')
    while time.time() - last[0] < IDLE_S and not os.path.exists(stop):
        if os.path.exists(job_file):
            try:
                with open(job_file, encoding='utf-8') as f:
                    job = json.load(f)
                os.replace(job_file, os.path.join(WATCH, name + '.last.json'))
                run(job)
            except (ValueError, KeyError, TypeError, OSError) as error:
                print('job refused:', error, flush=True)
                if os.path.exists(job_file):
                    os.replace(job_file, os.path.join(WATCH, name + '.bad.json'))
            last[0] = time.time()
        time.sleep(2)


def main():
    os.makedirs(WATCH, exist_ok=True)
    print('Watching', WATCH, flush=True)
    last = [time.time()]
    lanes = [threading.Thread(target=lane, args=(name, last)) for name in ('job', 'console')]
    for t in lanes:
        t.start()
    while any(t.is_alive() for t in lanes):
        with open(os.path.join(WATCH, 'alive'), 'w') as f:
            f.write(str(int(time.time())))
        time.sleep(3)


if __name__ == '__main__':
    main()
