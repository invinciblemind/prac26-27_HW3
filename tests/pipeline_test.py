"""Protocol tests use a fake ga; these data are never research results."""

import csv
import os
from pathlib import Path
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest


ANALYZE = Path(sys.argv.pop(1)).resolve()
PROJECT = Path(sys.argv.pop(1)).resolve()
RUNNER = PROJECT / 'scripts/run_experiments.sh'
HEADER = ['i', 'run', 'pmut', 'seed', 'cpu_seconds', 'criterion']


def protocol_rows():
    return [[str(i), str(r), format(0.0004 * 1.5**i, '.17g'),
             str(2**64 - 1 - i * 10 - r), str(r / 4), str(i * 10 + r + 2)]
            for i in range(10) for r in range(1, 11)]


def write_csv(path, rows, header=HEADER, newline='\n'):
    with path.open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator=newline)
        writer.writerow(header)
        writer.writerows(rows)


class PipelineTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='hw3 pipeline ')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.log = self.root / 'calls.log'
        self.fake = self.root / 'fake ga'
        self.fake.write_text('''#!/usr/bin/env python3
import argparse, os, pathlib, sys
p=argparse.ArgumentParser()
p.add_argument('--series',type=int,required=True)
p.add_argument('--run',type=int,required=True)
p.add_argument('--output-dir',type=pathlib.Path,required=True)
a=p.parse_args()
with open(os.environ['HW3_TEST_LOG'],'a') as f: f.write(f'{a.series},{a.run}\\n')
if os.environ.get('HW3_TEST_FAIL_RUN')==str(a.run):
 print('deliberately failed',file=sys.stderr)
 print('not a successful row')
 sys.exit(7)
a.output_dir.mkdir(parents=True,exist_ok=True)
prefix=f'series_{a.series}_run_{a.run}'
for suffix in ('_sol.txt','_sol_after100.txt'):
 (a.output_dir/(prefix+suffix)).write_text(('-'*50+'\\n')*50)
row=f'{a.series},{a.run},{0.0004*1.5**a.series:.17g},{2**64-1-a.series*10-a.run},{a.run/4},{a.series*10+a.run+2}'
mode=os.environ.get('HW3_TEST_BAD_ROW','')
if mode=='noise': print('extra stdout')
if mode=='pmut': row=row.replace(row.split(',')[2],'0.5',1)
if mode=='infinite':
 parts=row.split(','); parts[4]='1e999'; row=','.join(parts)
if mode=='ids': row='9,10,'+row.split(',',2)[2]
print(row)
''')
        self.fake.chmod(0o755)
        # C is available on every target OS, unlike a host-injected C.UTF-8 locale on macOS.
        self.env = dict(os.environ, HW3_TEST_LOG=str(self.log), LC_ALL='C')

    def command(self, args, success=True, env=None):
        process = subprocess.run([str(x) for x in args], capture_output=True,
                                 text=True, env=env or self.env, timeout=30)
        self.assertEqual(process.returncode == 0, success,
                         (args, process.returncode, process.stdout, process.stderr))
        self.assertEqual(process.stdout, '')
        return process

    def batch(self, directory, series=None, success=True, env=None):
        args = ['bash', RUNNER]
        if series is not None:
            args.append(str(series))
        return self.command(args + ['--output-dir', directory, '--ga', self.fake], success, env)

    def analyze(self, source, destination, success=True):
        return self.command([ANALYZE, '--input', source, '--output', destination], success)

    def check_summary(self, path):
        with path.open(newline='') as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual(len(rows), 10)
        for i, row in enumerate(rows):
            self.assertEqual(int(row['i']), i)
            self.assertEqual(int(row['stability']), 9)
            self.assertEqual(int(row['quality']), i * 10 + 3)
            self.assertEqual(float(row['max_cpu_seconds']), 2.5)

    def test_batch_full_resume_and_analysis(self):
        directory = self.root / 'results with spaces'
        summary = directory / 'summary.csv'
        self.batch(directory, 2)
        self.analyze(directory / 'runs.csv', summary, success=False)
        self.assertFalse(summary.exists())
        self.batch(directory)
        self.assertEqual(len(self.log.read_text().splitlines()), 100)
        self.batch(directory)
        self.assertEqual(len(self.log.read_text().splitlines()), 100)
        self.analyze(directory / 'runs.csv', summary)
        self.check_summary(summary)
        self.assertEqual(len(list(directory.glob('*_sol*.txt'))), 200)
        (directory / 'series_0_run_1_sol.txt').unlink()
        self.batch(directory, 0, success=False)
        self.assertEqual(len(self.log.read_text().splitlines()), 100)

    def test_failure_stops_and_resume_preserves_successes(self):
        directory = self.root / 'failed'
        self.batch(directory, 0, success=False,
                   env=dict(self.env, HW3_TEST_FAIL_RUN='3'))
        with (directory / 'runs.csv').open() as stream:
            self.assertEqual(len(list(csv.reader(stream))), 3)  # Header and two successful runs.
        self.assertEqual(len(self.log.read_text().splitlines()), 3)
        protocol = directory / 'runs.csv'
        protocol.write_bytes(protocol.read_bytes().rstrip(b'\n'))
        self.batch(directory, 0)
        self.assertEqual(len(self.log.read_text().splitlines()), 11)
        with (directory / 'runs.csv').open() as stream:
            self.assertEqual(len(list(csv.reader(stream))), 11)

    def test_bad_ga_output_and_lock_cleanup(self):
        for mode in ('noise', 'pmut', 'infinite', 'ids'):
            with self.subTest(mode=mode):
                directory = self.root / mode
                self.batch(directory, 0, success=False,
                           env=dict(self.env, HW3_TEST_BAD_ROW=mode))
                self.assertEqual((directory / 'runs.csv').read_text(), ','.join(HEADER) + '\n')
                self.assertFalse((directory / '.experiments.lock').exists())

    def test_existing_protocol_and_lock_errors(self):
        directory = self.root / 'existing'
        directory.mkdir()
        rows = protocol_rows()
        write_csv(directory / 'runs.csv', [rows[0], rows[0]])
        self.batch(directory, 0, success=False)
        self.assertFalse(self.log.exists())
        self.assertFalse((directory / '.experiments.lock').exists())
        (directory / '.experiments.lock').mkdir()
        self.batch(directory, 0, success=False)
        self.assertTrue((directory / '.experiments.lock').is_dir())

    def test_shuffled_crlf_protocol(self):
        source = self.root / 'runs.csv'
        summary = self.root / 'nested/summary.csv'
        rows = protocol_rows()
        random.Random(42).shuffle(rows)
        write_csv(source, rows, newline='\r\n')
        self.analyze(source, summary)
        self.check_summary(summary)
        self.analyze(source, source, success=False)
        self.assertEqual(len(source.read_text().splitlines()), 101)

    def test_invalid_protocols_do_not_overwrite_summary(self):
        cases = []
        for field, value in [(0, '10'), (1, '0'), (1, '11'), (2, '0.5'),
                             (2, 'nan'), (3, '-1'), (3, str(2**64)),
                             (4, '-1'), (4, 'inf'), (4, '1e999'), (4, '1x'),
                             (5, '2501'), (5, '1.5'), (5, '-1'), (5, '')]:
            rows = protocol_rows()
            rows[0][field] = value
            cases.append(rows)
        rows = protocol_rows(); rows[1] = rows[0][:]; cases.append(rows)
        cases.append(protocol_rows()[:-1])
        cases.append(protocol_rows() + [protocol_rows()[0]])
        rows = protocol_rows(); rows[0].append('extra'); cases.append(rows)
        rows = protocol_rows(); rows[0].pop(); cases.append(rows)
        cases.append(protocol_rows() + [[]])
        for index, rows in enumerate(cases):
            with self.subTest(case=index):
                source = self.root / 'bad.csv'
                summary = self.root / 'summary.csv'
                write_csv(source, rows)
                summary.write_text('previous summary')
                error = self.analyze(source, summary, success=False)
                self.assertTrue(error.stderr.startswith('analyze:'))
                self.assertEqual(summary.read_text(), 'previous summary')
        source.write_text('wrong header\n')
        self.analyze(source, summary, success=False)
        source.write_text('')
        self.analyze(source, summary, success=False)

    @unittest.skipUnless(shutil.which('gnuplot'), 'gnuplot is installed separately')
    def test_graphs(self):
        source = self.root / 'runs.csv'
        write_csv(source, protocol_rows())
        self.analyze(source, self.root / 'summary.csv')
        for zero_range in (False, True):
            if zero_range:
                write_csv(self.root / 'summary.csv', [[i, 0, 3, 0] for i in range(10)],
                          header=['i', 'stability', 'quality', 'max_cpu_seconds'])
            self.command(['gnuplot', '-c', PROJECT / 'scripts/plot_results.gp', self.root])
            for name in ('stability.png', 'quality.png', 'time.png'):
                data = (self.root / name).read_bytes()
                self.assertEqual(data[:8], b'\x89PNG\r\n\x1a\n')
                self.assertEqual(struct.unpack('>II', data[16:24]), (1000, 650))


if __name__ == '__main__':
    unittest.main()
