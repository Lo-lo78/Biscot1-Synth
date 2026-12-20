#!/usr/bin/env python3
"""Offline C++20 preflight. Does not build/run a JUCE app or publish anything."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
test=root/'Tests'
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline',type=Path,help='Unmodified TEST32.60 source root for exact SID/PRG byte comparison')
p.add_argument('--benchmarks',type=Path,help='Private Benchmark_privati directory from the user checkpoint')
p.add_argument('--cxx',default='g++')
opt=p.parse_args()
cpu=root/'ThirdParty/libsidplayfp/src'
def run(command,**kw):
    subprocess.run([str(x) for x in command],check=True,**kw)
with tempfile.TemporaryDirectory(prefix='biscot-migration-') as tmp:
    t=Path(tmp)
    def build(src,name,source,with_cpu=False,defines=()):
        exe=t/(name+('.exe' if os.name=='nt' else ''))
        cmd=[opt.cxx,'-std=c++20','-O1','-I'+str(source),'-I'+str(test),*defines]
        if with_cpu: cmd+=['-DHAVE_CXX20','-I'+str(cpu)]
        cmd+=[src]
        if with_cpu: cmd += [cpu/'EventScheduler.cpp',cpu/'c64/CPU/mos6510.cpp']
        run([*cmd,'-o',exe]);return exe
    args=[]
    if opt.benchmarks:
        b=opt.benchmarks.resolve()
        args=[b/'prima prova.biscot-c64project',b/'bassoloso2.biscot-c64project']
    exe=build(test/'TrackerC64CompilerInputTest.cpp','resolved',root/'Source',True,('-DTEST_GENERAL_NATIVE',))
    outputs=t/'resolved-images'
    run([exe,*args],env={**os.environ,'BISCOT_TEST_OUTPUT_DIR':str(outputs)})
    if opt.baseline:
        original=opt.baseline.resolve()/'Source'
        exe=build(test/'TrackerC64CompilerInputTest.cpp','legacy',original,defines=('-DBASELINE',))
        base_outputs=t/'legacy-images'
        run([exe,*args],env={**os.environ,'BISCOT_TEST_OUTPUT_DIR':str(base_outputs)})
        a,b={f.name:f for f in outputs.iterdir()},{f.name:f for f in base_outputs.iterdir()}
        if not a or a.keys()!=b.keys() or any(a[k].read_bytes()!=b[k].read_bytes() for k in a):
            raise RuntimeError('Legacy baseline mismatch')
        print(f'Pristine TEST32.60 vs migration: {len(a)} SID/PRG files byte-identical',flush=True)
    exe=build(test/'TrackerC64NativeVerifyTest.cpp','native-verify',root/'Source',True)
    extra=[args[0],opt.benchmarks.resolve()/'Portamentio_Native_Research_10_ZeroPageFree_66sec.sid'] if args else []
    run([exe,*extra])
    exe=build(test/'TrackerC64NativeCompilerTest.cpp','native-compiler',root/'Source',True)
    run([exe,*args])
    exe=build(test/'TrackerC64FixedGridTest.cpp','fixed-grid',root/'Source',True)
    run([exe])
    exe=build(test/'TrackerC64ContinuousSongTest.cpp','continuous-song',root/'Source',True)
    run([exe])
    exe=build(test/'TrackerC64OrderGridTest.cpp','order-grid',root/'Source',True)
    run([exe])
    exe=build(test/'TrackerC64ModulationTest.cpp','modulation',root/'Source',True)
    run([exe])
    exe=build(test/'TrackerC64LaneCompilerTest.cpp','lane',root/'Source',True)
    run([exe])
    exe=build(test/'TrackerC64FragmentControlsTest.cpp','fragments',root/'Source')
    run([exe])
    if args:
        exe=build(test/'Research10Compare.cpp','compare-zero',root/'Source',True)
        b=opt.benchmarks.resolve()
        comparison=[exe,b/'Portamentio_Native_Research_05_66sec.sid',b/'Portamentio_Native_Research_10_ZeroPageFree_66sec.sid','10000','0x13ca']
        run(comparison)
        run([*comparison,'5000'])
        run([exe,'--legacy-compare',b/'dajece.sid',b/'dajece_TEST32.58.sid'])
    print('Migration preflight passed. No Windows, audio or physical hardware claim.',flush=True)
