from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'Source/SidResidFilter.cpp').read_text(); n=(r/'Source/SidNativeSession.h').read_text(); t=(r/'Tests/SidResidFastPathTest.cpp').read_text()
assert 'if(fc==v)return;fc=v;fixed=false;' in s
assert 'if(!cacheable)p.fixed=false;' in s
assert 'p.fixed&&p.fixedInput==vi&&p.fixedCount==count&&p.fixedRes==res' in s
assert 'h.biscotVc()==hc' in s and 'b.biscotVc()==bc' in s
assert 'a.fixed=b.fixed;' in s and 'fixed=false;hp=bp=lp=' in s
assert 'ref.restore(ref.snapshot())' in t
assert 'pcm[m_bufferpos' not in n and '++m_bufferpos;' in n
assert 'player.mix(' not in '\n'.join(x for x in n.splitlines() if not x.lstrip().startswith('//'))
assert n.index('const bool direct=chips==1')<n.index('for(int i=0;i<n;++i)')
print('OK: exact persistent equilibrium, snapshot invalidation, no unused PCM conversion, fixed mix matrix')
