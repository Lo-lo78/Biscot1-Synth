"""Strip only explicitly approved native Song FX additions before comparison
with the known byte-for-byte original SID DSP reference (TEST0.2.15).
This preserves the historical protection of synth core equations.
"""
def restore_test3180_live_memo(dsp):
    # TEST32.48: only the new independent waveform gain may differ.
    gain = '  const int waveGainId=liveWaveVolumeIndex(i,SidWaveCore::noiseTonalWave(integer(param(22+i))));\n  if(waveGainId>=0){const double db=param(waveGainId);if(db!=0.)wave*=waveVolumeGain(db);}\n'
    assert dsp.count(gain)==1, "Unreviewed waveform gain implementation"
    dsp=dsp.replace(gain,'',1)
    # TEST32.24: restore only audited independent tonal key follow.
    for new, old in {'  const float chromaticPitch=arpBase+param(25+i)+param(28+i)/100.f+v.bend*param(91+i)\n    +mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.arpPitch\n    +v.drift*param(13+i)*0.50f;\n  const bool fixedPitch=param(346+i)>.5f;\n  const float pitch=fixedPitch?liveFixedTonalPitch(param(25+i),param(28+i),mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.drift*param(13+i)*0.50f,soundTrackerVoice?soundTrackerPitchSmooth[size_t(i)]:0.f):chromaticPitch;': '  const float pitch=arpBase+param(25+i)+param(28+i)/100.f+v.bend*param(91+i)\n    +mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.arpPitch\n    +v.drift*param(13+i)*0.50f;', '  noiseIncrements[(size_t)i]=liveNoiseIncrement(liveNoisePitchMemo[size_t(i)],chromaticPitch,increments[size_t(i)],sampleRateHz,param(313+i),param(316+i)>.5f,!fixedPitch);': '  noiseIncrements[(size_t)i]=liveNoiseIncrement(liveNoisePitchMemo[size_t(i)],pitch,increments[size_t(i)],sampleRateHz,param(313+i),param(316+i)>.5f);'}.items():
        assert dsp.count(new)==1, "Unreviewed tonal key follow change"
        dsp=dsp.replace(new,old,1)
    # TEST32.17: remove only the independently tested noise tuning dispatch.
    for new, old in {
        " std::array<double,3> frequencies{},increments{},noiseIncrements{};": " std::array<double,3> frequencies{},increments{};",
        "  noiseIncrements[(size_t)i]=liveNoiseIncrement(liveNoisePitchMemo[size_t(i)],pitch,increments[size_t(i)],sampleRateHz,param(313+i),param(316+i)>.5f);\n": "",
        "livePulseCaches,noiseIncrements);": "livePulseCaches);",
        "const double clockDelta=noiseIncrements[(size_t)i]/oversample;": "const double clockDelta=increments[(size_t)i]/oversample;",
    }.items():
        assert dsp.count(new)==1, "Unreviewed TEST32.17 noise tuning change"
        dsp=dsp.replace(new,old,1)
    # TEST31.87: alias to the same immutable prepared waveform tables.
    alias=' const auto& waveCore=*liveWaveTables;\n'
    assert dsp.count(alias)==1, "Unreviewed live wavetable alias"
    dsp=dsp.replace(alias,'',1)
    # TEST31.85: exact stage-specific envelope reads, generic reference retained.
    for new, old in {'  if constexpr(Path==SynthParamPath::generic){\n  amp[(size_t)i]=v.amp.tickTrigger(param(256+i)>0.5f,v.gate,\n      opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),\n      opSharedParam(40,i),opSharedParam(43,i),sampleRateHz);\n  mod[(size_t)i]=v.mod.tick(param(64+i),param(252+i),param(67+i),param(70+i),param(73+i),sampleRateHz);\n  }else{\n   const auto ampParam=[&](int slot){\n    constexpr int bases[]{34,249,37,40,43};return opSharedParam(bases[slot],i);\n   };\n   const auto modParam=[&](int slot){\n    constexpr int bases[]{64,252,67,70,73};return param(bases[slot]+i);\n   };\n   amp[(size_t)i]=v.amp.tickTriggerLive(param(256+i)>0.5f,v.gate,ampParam,sampleRateHz);\n   mod[(size_t)i]=v.mod.tickLive(modParam,sampleRateHz);\n  }\n': '  amp[(size_t)i]=v.amp.tickTrigger(param(256+i)>0.5f,v.gate,\n      opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),\n      opSharedParam(40,i),opSharedParam(43,i),sampleRateHz);\n  mod[(size_t)i]=v.mod.tick(param(64+i),param(252+i),param(67+i),param(70+i),param(73+i),sampleRateHz);\n', ' const float filterEnv=[&]{\n  if constexpr(Path==SynthParamPath::generic)return filterEnvelope.tick(param(118),param(255),param(119),param(120),param(121),sampleRateHz);\n  else return filterEnvelope.tickLive([&](int slot){\n   constexpr int ids[]{118,255,119,120,121};return param(ids[slot]);\n  },sampleRateHz);\n }();': ' const float filterEnv=filterEnvelope.tick(param(118),param(255),param(119),param(120),param(121),sampleRateHz);'}.items():
        assert dsp.count(new)==1, "Unreviewed TEST31.85 envelope dispatch"
        dsp=dsp.replace(new,old,1)
    # TEST31.84: exact static tuning reuse and live pulse cache dispatch.
    static_patches = {
        ' std::array<double,3> frequencies{},increments{};': ' std::array<double,3> frequencies{};',
        '  const auto& tuning=sidLiveTuning(livePitchMemo[size_t(i)],pitch,sampleRateHz,[&]{\n   return std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));\n  });\n  frequencies[(size_t)i]=tuning[0];increments[(size_t)i]=tuning[1];': '  frequencies[(size_t)i]=livePitchMemo[size_t(i)].get({pitch,sampleRateHz},[&]{return std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));});',
        ' std::array<double,3> widths{};': ' std::array<double,3> increments{frequencies[0]/sampleRateHz,frequencies[1]/sampleRateHz,\n                                 frequencies[2]/sampleRateHz};\n std::array<double,3> widths{};',
        'noiseCharacter,noiseCharacterChanged,param,[](float value){return integer(value);},livePulseCaches);': 'noiseCharacter,noiseCharacterChanged,param,[](float value){return integer(value);});',
    }
    for new, old in static_patches.items():
        assert dsp.count(new)==1, "Unreviewed TEST31.84 static tuning change"
        dsp=dsp.replace(new,old,1)
    # TEST31.83: restore only audited Main-only dispatch and scratch contract.
    routing_patches = {
        ' if constexpr(Path!=SynthParamPath::generic){\n  if(Path==SynthParamPath::dual || synthMainOnly(multichannel,routes)){\n   left=synthMainOutput(dry[0],filterPair[0]*filterGain,normTotal,model6581,masterGain,outputStages[0]);\n   right=synthMainOutput(dry[1],filterPair[1]*filterGain,normTotal,model6581,masterGain,outputStages[1]);\n   return true; // buffer already cleared; stems are scratch, not auxiliary audio\n  }\n }\n': '',
        'bool BiscotProcessor::renderOne(': 'void BiscotProcessor::renderOne(',
        '   if constexpr(Path!=SynthParamPath::dual){stems[(size_t)i*2]=l;stems[(size_t)i*2+1]=r;}': '   stems[(size_t)i*2]=l;stems[(size_t)i*2+1]=r;',
        '  return false;\n }\n // Explicit legacy mode': '  return;\n }\n // Explicit legacy mode',
        ' return false;\n}\n': '}\n',
    }
    for new, old in routing_patches.items():
        assert dsp.count(new)==1, "Unreviewed TEST31.83 Main routing change"
        dsp=dsp.replace(new,old,1)
    # TEST31.82: the adaptive reference loop remains verbatim. Only undo
    # the exact audited dispatch and two redundant calculations.
    patches = {
        ' const bool direct1x=Path!=SynthParamPath::generic && !hot;\n if(direct1x)accumulated=renderLiveOscillators1x(voices,waveCore,increments,widths,\n     noiseCharacter,noiseCharacterChanged,param,[](float value){return integer(value);});\n else ': ' ',
        ' int oversample=1;\n if(hot){const double maxInc=std::max({frequencies[0],frequencies[1],frequencies[2]})/sampleRateHz;\n         oversample=2;': ' const double maxInc=std::max({frequencies[0],frequencies[1],frequencies[2]})/sampleRateHz;\n int oversample=1;\n if(hot){oversample=2;',
        ' double wave=direct1x?accumulated[(size_t)i]:accumulated[(size_t)i]/oversample;': ' double wave=accumulated[(size_t)i]/oversample;',
    }
    for new, old in patches.items():
        assert dsp.count(new)==1, "Unreviewed TEST31.82 oscillator dispatch"
        dsp=dsp.replace(new,old,1)
    adapter = '\n // The generic specialization retains the original tracker/Digi-aware reads.\n const auto param=[this](int index){return renderParam<Path>(index);};\n const bool share=[this]{\n  if constexpr(Path==SynthParamPath::generic)return false;\n  else return liveSynthChordMaster<Path>(parameters,dualRenderMode,dualRenderMaster);\n }();\n const auto opSharedParam=[this,share](int base,int op){\n  if constexpr(Path==SynthParamPath::generic)return this->opSharedParam(base,op);\n  else return renderParam<Path>(base+(share?0:op));\n };\n const auto processLfo=[this](int op,const std::array<float,3>& prev){return this->processLfo<Path>(op,prev);};\n const auto processFilterPair=[this](const float* input,float reg,float res){return this->processFilterPair<Path>(input,reg,res);};\n'
    assert dsp.count(adapter)==1, "Unreviewed live parameter adapter change"
    dsp=dsp.replace(adapter,"\n",1)
    # TEST31.80 exact live coefficient memoization and equivalent stereo filter pair.
    assert dsp.count('for(int j=0;j<3;++j){if(!lfoUsedCached[size_t(j)])continue;const int base=122+j*23;\n  cutoffMod+=')==1
    dsp=dsp.replace('for(int j=0;j<3;++j){if(!lfoUsedCached[size_t(j)])continue;const int base=122+j*23;\n  cutoffMod+=','for(int j=0;j<3;++j){const int base=122+j*23;\n  cutoffMod+=')
    assert dsp.count('const double smoothing=port<=0?1.:livePortamentoMemo[size_t(i)].get({port,sampleRateHz},[&]{return 1.-std::exp(-1./(sampleRateHz*port));});')==1
    dsp=dsp.replace('const double smoothing=port<=0?1.:livePortamentoMemo[size_t(i)].get({port,sampleRateHz},[&]{return 1.-std::exp(-1./(sampleRateHz*port));});','const double smoothing=port<=0?1.:1.-std::exp(-1./(sampleRateHz*port));')
    assert dsp.count('frequencies[(size_t)i]=livePitchMemo[size_t(i)].get({pitch,sampleRateHz},[&]{return std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));});')==1
    dsp=dsp.replace('frequencies[(size_t)i]=livePitchMemo[size_t(i)].get({pitch,sampleRateHz},[&]{return std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));});','frequencies[(size_t)i]=std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));')
    assert dsp.count('const float inputDb=param(6);\n const float filterInputGain=liveGainMemo[0].get({inputDb},[&]{return gain(inputDb);});')==1
    dsp=dsp.replace('const float inputDb=param(6);\n const float filterInputGain=liveGainMemo[0].get({inputDb},[&]{return gain(inputDb);});','const float filterInputGain=gain(param(6));')
    assert dsp.count('const float filterDb=param(7),masterDb=param(8);\n const float filterGain=liveGainMemo[1].get({filterDb},[&]{return gain(filterDb);});\n const double masterGain=liveGainMemo[2].get({masterDb},[&]{return gain(masterDb);});')==1
    dsp=dsp.replace('const float filterDb=param(7),masterDb=param(8);\n const float filterGain=liveGainMemo[1].get({filterDb},[&]{return gain(filterDb);});\n const double masterGain=liveGainMemo[2].get({masterDb},[&]{return gain(masterDb);});','const float filterGain=gain(param(7));\n const double masterGain=gain(param(8));')
    assert dsp.count(' const auto filterPair=processFilterPair(filterInput,filterRegister,resMod);\n if(!multichannel){\n  std::array<float,8> sources{};')==1
    dsp=dsp.replace(' const auto filterPair=processFilterPair(filterInput,filterRegister,resMod);\n if(!multichannel){\n  std::array<float,8> sources{};',' if(!multichannel){\n  std::array<float,8> sources{};')
    assert dsp.count('filterPair[size_t(ch)]*filterGain')==2
    dsp=dsp.replace('filterPair[size_t(ch)]*filterGain','processFilter(filterInput[ch],filterRegister,ch,resMod)*filterGain')
    return dsp

def without_native_song_fx(dsp):
    # TEST31.78.1: only live Dual mode 2 extends the historical Chord
    # normalization. DualSidSynthTest checks all legacy and Dual mode values.
    current = ' const double normTotal=0.0001+(synthChordNormalization(integer(param(3)),dualRenderOwner==this)?3.0:1.0);'
    legacy = ' const double normTotal=0.0001+(integer(param(3))==1?3.0:1.0);'
    assert dsp.count(current)==1, 'Unreviewed Dual SID normalization change'
    dsp=dsp.replace(current,legacy,1)
    patches={
       '  if(songMixActive)oscOut[(size_t)i]*=songMixer[(size_t)i];\n':'',
       '''  if(songFxModeActive && songFx[(size_t)i].sidechainSource>0){
   const int src=songFx[(size_t)i].sidechainSource-1;
   oscOut[(size_t)i]*=songFx[(size_t)i].duckGain(amp[(size_t)src]);
  }
''':'',
       '  if(songFxModeActive)songFx[(size_t)i].process(l,r,l,r,tempoBpm);\n':'',
       '''  float l=x*(1.f-std::max(0.f,pan));
  float r=x*(1.f+std::min(0.f,pan));
''':'''  const float l=x*(1.f-std::max(0.f,pan));
  const float r=x*(1.f+std::min(0.f,pan));
'''
    }
    for old,new in patches.items():
        assert old in dsp, 'Native Song FX change missing/unexpected; audit required: '+old[:55]
        dsp=dsp.replace(old,new)
    return dsp


def restore_legacy_sid_noise_dsp(dsp: str) -> str:
    """Restore only the audited SID noise clock experiment for legacy DSP hashes.

    The complete replacement region has a fixed SHA-256 fingerprint, so this
    does NOT suppress any other DSP changes. The old byte-for-byte reference
    checksum still detects changes anywhere outside this single audited block.
    """
    import hashlib

    noise_start='    // The clean noise retains its original 4 updates per oscillator cycle.\n'
    noise_end='   }\n   msb[(size_t)i]='
    assert dsp.count(noise_start)==1 and dsp.count(noise_end)==1
    noise_block=dsp[dsp.index(noise_start):dsp.index(noise_end,dsp.index(noise_start))]
    assert hashlib.sha256(noise_block.encode()).hexdigest()=='ce013539add218a58aefa55ee3e88f351288665c7cb26175c0afb66712ca70f7', 'SID noise implementation changed unexpectedly'
    legacy_noise_block='    v.noiseClock+=increments[(size_t)i]*4./oversample;\n    while(v.noiseClock>=1.){\n     v.noiseClock-=1.;\n     v.cleanNoiseSeed=(v.cleanNoiseSeed*1103515245ULL+12345ULL)%2147483647ULL;\n     const double clean=(double)v.cleanNoiseSeed/1073741823.5-1.;\n     const float character=limit(param(9),0.f,1.f);\n     if(character<=0.f)v.noise=(float)clean;\n     else{\n      uint32_t sid=(uint32_t)(v.sidNoiseSeed%8388608ULL);\n      if(sid==0)sid=8388607U;\n      const uint32_t feedback=((sid>>17)^(sid>>22))&1U;\n      sid=((sid<<1)&0x7fffffU)|feedback;\n      v.sidNoiseSeed=sid;\n      const int dac=((sid>>22)&1U)*128+((sid>>20)&1U)*64+\n        ((sid>>16)&1U)*32+((sid>>13)&1U)*16+\n        ((sid>>11)&1U)*8+((sid>>7)&1U)*4+\n        ((sid>>4)&1U)*2+((sid>>2)&1U);\n      const double coloured=dac/127.5-1.;\n      v.noise=(float)(clean*(1.-character)+coloured*character);\n     }\n    }\n'
    return dsp.replace(noise_block, legacy_noise_block, 1)


def restore_legacy_ahdsr_dsp(dsp: str) -> str:
    """Normalize only the three audited TEST0.2.46 AHDSR renderOne calls.

    This keeps historic SHA-256 regressions meaningful; it does not allow any
    other oscillator/filter/DSP edits. Independent Hold sample-clock behavior
    is covered by SidAhdsrHoldTest.cpp.
    """
    replacements = {
        'v.amp.tick(opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),opSharedParam(40,i),sampleRateHz)':
            'v.amp.tick(opSharedParam(34,i),opSharedParam(37,i),opSharedParam(40,i),sampleRateHz)',
        'v.mod.tick(param(64+i),param(252+i),param(67+i),param(70+i),sampleRateHz)':
            'v.mod.tick(param(64+i),param(67+i),param(70+i),sampleRateHz)',
        'filterEnvelope.tick(param(118),param(255),param(119),param(120),sampleRateHz)':
            'filterEnvelope.tick(param(118),param(119),param(120),sampleRateHz)',
    }
    for new, legacy in replacements.items():
        assert dsp.count(new)==1, 'Unreviewed AHDSR DSP modification: '+new
        dsp=dsp.replace(new,legacy,1)
    return dsp


def restore_live_automation_dsp(dsp: str) -> str:
    """Undo exactly the reviewed TEST0.2.47 live-control wiring for old hashes.

    The original TEST0.2.15 SHA-256 reference remains the authority for every
    unchanged sample equation. Unknown edits are never normalized: each of the
    seven intended modifications is matched verbatim and counted once.
    New live behavior is tested independently by SidLiveAutomationTest.cpp and
    verify_live_automation_wiring.py.
    """
    # TEST0.2.52: restore only the audited sample-synchronous glide routing
    # before the existing 0.2.49-0.2.51/historical DSP checksum normalizers.
    # All original pitch and synthesis equations remain byte-for-byte guarded.
    def restore_exact(new, old, label):
        nonlocal dsp
        assert dsp.count(new)==1, 'Unreviewed glide change: '+label
        dsp=dsp.replace(new,old,1)

    # Fractional Tracker transpose: undo only its additive pitch target and
    # the SID Seq latched root correction. Non-Tracker voices carry zero.
    restore_exact('   const double targetNote=v.note+v.trackerFine;\n'
                  '   v.noteSmooth+=(targetNote-v.noteSmooth)*smoothing;',
                  '   v.noteSmooth+=(v.note-v.noteSmooth)*smoothing;', 'Tracker fractional glide target')
    restore_exact('panPitchMotion[(size_t)i].add(noteBefore,targetNote,v.noteSmooth);',
                  'panPitchMotion[(size_t)i].add(noteBefore,v.note,v.noteSmooth);', 'Tracker fractional pan trajectory')
    restore_exact('   arpBase+=float(v.trackerFine);\n', '', 'Tracker fractional arp root')

    # TEST26/27: precisely remove new opt-in event pan, retaining old pitch/pan guard.
    restore_exact('   v.eventPan.begin(nextEventPanDirection);nextEventPanDirection=-nextEventPanDirection;\n', '', 'global event pan')
    restore_exact('  }\n }\n\n // Advance all three SID phase accumulators together.', '  }\n }\n // Advance all three SID phase accumulators together.', 'event pan spacing')
    restore_exact('  const float autoAmount=param(296+i),envAmount=param(302+i);\n'
                  '  const float legacyPan=param(19+i)+mod[(size_t)i]*param(49+i)+panMod[(size_t)i]+v.pingPongPan.tick(param(259+i),panPitchCoefficient[(size_t)i]);\n'
                  '  xfade[(size_t)i]=limit((autoAmount!=0.f||envAmount!=0.f)?v.eventPan.tick(autoAmount,param(299+i),envAmount,param(305+i),amp[size_t(i)],v.gate,sampleRateHz):legacyPan,-1.f,1.f);',
                  '  xfade[(size_t)i]=limit(param(19+i)+mod[(size_t)i]*param(49+i)+panMod[(size_t)i]\n'
                  '                      +v.pingPongPan.tick(param(259+i),panPitchCoefficient[(size_t)i]),-1.f,1.f);', 'optional event pan output')

    # 0.2.52 default-zero fast path: no pitch-motion calculations when off.
    restore_exact(' // Skip glide math entirely for legacy presets with Ping Pong Pan Off.\n'
                  ' std::array<bool,3> panPitchSyncActive{};\n'
                  ' for(int i=0;i<3;++i)panPitchSyncActive[(size_t)i]=\n'
                  '  param(259+i)!=0.f || voices[(size_t)i].pingPongPan.depth!=0.f;\n',
                  '', 'zero-depth CPU fast path')
    restore_exact('if(panPitchSyncActive[(size_t)i])panPitchMotion[(size_t)i].add(arpBefore,target,v.arpPitch);',
                  'panPitchMotion[(size_t)i].add(arpBefore,target,v.arpPitch);',
                  'SID Seq conditional motion')
    restore_exact('if(panPitchSyncActive[(size_t)i])panPitchMotion[(size_t)i].add(arpBefore,destination,v.arpPitch);',
                  'panPitchMotion[(size_t)i].add(arpBefore,destination,v.arpPitch);',
                  'classical conditional motion')
    restore_exact('if(panPitchSyncActive[(size_t)i] && !(integer(param(76+i))==1 && sidSeq[(size_t)i].latch.count>0))',
                  'if(!(integer(param(76+i))==1 && sidSeq[(size_t)i].latch.count>0))',
                  'portamento conditional motion')
    restore_exact('if(panPitchSyncActive[(size_t)i])panPitchCoefficient[(size_t)i]=panPitchMotion[(size_t)i].coefficient();',
                  'panPitchCoefficient[(size_t)i]=panPitchMotion[(size_t)i].coefficient();',
                  'conditional coefficient')
    restore_exact(
      ' std::array<bool,3> pingPongEvent{};\n'
      ' std::array<SidPitchGlideMotion,3> panPitchMotion{};\n'
      ' std::array<float,3> panPitchCoefficient{1.f,1.f,1.f};\n',
      ' std::array<bool,3> pingPongEvent{},pingPongAttack{};\n',
      'per-sample glide buffers')
    restore_exact('pingPongEvent[(size_t)i]=ahdsrReattack;',
                  'pingPongEvent[(size_t)i]=pingPongAttack[(size_t)i]=ahdsrReattack;',
                  'retrigger event')
    restore_exact('   const float arpBefore=v.arpPitch;\n'
                  '   v.arpPitch+=(target-v.arpPitch)*coefficient;\n'
                  '   if(std::abs(target-v.arpPitch)<0.00001f)v.arpPitch=target;\n'
                  '   panPitchMotion[(size_t)i].add(arpBefore,target,v.arpPitch);',
                  '   v.arpPitch+=(target-v.arpPitch)*coefficient;\n'
                  '   if(std::abs(target-v.arpPitch)<0.00001f)v.arpPitch=target;',
                  'SID Seq pitch sampling')
    restore_exact('    const float arpBefore=v.arpPitch;\n'
                  '    v.arpPitch+=(destination-v.arpPitch)*(glide<=0.f?1.f:limit(1.f/(float)(sampleRateHz*(0.002+glide*0.3)),0.0001f,1.f));\n'
                  '    panPitchMotion[(size_t)i].add(arpBefore,destination,v.arpPitch);',
                  '    v.arpPitch+=(destination-v.arpPitch)*(glide<=0.f?1.f:limit(1.f/(float)(sampleRateHz*(0.002+glide*0.3)),0.0001f,1.f));',
                  'classical arp pitch sampling')
    restore_exact('   const double noteBefore=v.noteSmooth;\n'
                  '   v.noteSmooth+=(v.note-v.noteSmooth)*smoothing;\n'
                  '   // SID Seq uses its own latched root instead of noteSmooth; in all other\n'
                  '   // modes the oscillator\'s pitch includes both portamento and arpPitch.\n'
                  '   if(!(integer(param(76+i))==1 && sidSeq[(size_t)i].latch.count>0))\n'
                  '    panPitchMotion[(size_t)i].add(noteBefore,v.note,v.noteSmooth);',
                  '   v.noteSmooth+=(v.note-v.noteSmooth)*smoothing;',
                  'portamento pitch sampling')
    restore_exact('  frequencies[(size_t)i]=std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));\n  panPitchCoefficient[(size_t)i]=panPitchMotion[(size_t)i].coefficient();\n  if(pingPongEvent[(size_t)i]){\n   // One flip per audible arp grid or cyclical AHDSR Attack. When pitch\n   // slides, the side will use the exact SAME glide rate on this sample.\n   // When pitch jumps (or remains unchanged), switch immediately.\n   if(panPitchMotion[(size_t)i].moving() && panPitchCoefficient[(size_t)i]<1.f)\n    v.pingPongPan.advance();\n   else v.pingPongPan.advanceAtAttack(param(259+i));\n  }\n',
                  '  frequencies[(size_t)i]=std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));\n',
                  'glide pan event after note and arp pitch')
    restore_exact('  } // Through Release, keep the clocked frequency arp; never retrigger the ADSR.\n }\n std::array<double,3> frequencies{};',
                  '  } // Through Release, keep the clocked frequency arp; never retrigger the ADSR.\n  if(pingPongEvent[(size_t)i]){\n   // The automatic AHDSR reattack is an Attack *on this sample*, not a\n   // continuous-pan modulation. Snap before the oscillator is mixed.\n   if(pingPongAttack[(size_t)i])v.pingPongPan.advanceAtAttack(param(259+i));\n   else v.pingPongPan.advance();\n  }\n }\n std::array<double,3> frequencies{};',
                  'original event placement')
    restore_exact('v.pingPongPan.tick(param(259+i),panPitchCoefficient[(size_t)i])',
                  'v.pingPongPan.tick(param(259+i))','output pan coefficient')

    # TEST0.2.49: narrowly undo only the new alternate-pan wiring. Every
    # occurrence is verified before the historic JSFX DSP checksum is computed.
    cycle = ('  // A cyclic AHDSR reattack also requests a pan flip. Merge with any\n'
             '  // simultaneous arp grid edge below instead of flipping twice.\n'
             '  const bool ahdsrReattack=param(256+i)>0.5f && v.gate && v.amp.stage==0;\n'
             '  pingPongEvent[(size_t)i]=pingPongAttack[(size_t)i]=ahdsrReattack;\n')
    assert dsp.count(cycle)==1, 'Unexpected Ping Pong AHDSR trigger wiring'
    dsp=dsp.replace(cycle,'',1)
    # TEST0.2.50: step events change stereo only; remove exact audited wiring
    # before comparing all unchanged synthesis equations to the old hash.
    new_wiring = [
      (' // At most one pan alternation per operator and sample: an AHDSR reattack\n'
       ' // may coincide with an arpeggiator grid edge.\n'
       ' std::array<bool,3> pingPongEvent{},pingPongAttack{};\n'),
      '   if(seq.lastTick)pingPongEvent[(size_t)i]=true;\n',
      '   if(event.edge && event.note>=0)pingPongEvent[(size_t)i]=true;\n',
      ('  if(pingPongEvent[(size_t)i]){\n'
       '   // The automatic AHDSR reattack is an Attack *on this sample*, not a\n'
       '   // continuous-pan modulation. Snap before the oscillator is mixed.\n'
       '   if(pingPongAttack[(size_t)i])v.pingPongPan.advanceAtAttack(param(259+i));\n'
       '   else v.pingPongPan.advance();\n'
       '  }\n'),
    ]
    for addition in new_wiring:
        assert dsp.count(addition)==1, 'Unexpected TEST0.2.50 arp pan DSP change: '+addition
        dsp=dsp.replace(addition,'\n' if addition.startswith('  if(pingPongEvent') else '',1)
    pan = ('  // Add a signed L/R alternating offset before the legacy pan clamp;\n'
           '  // old presets are bit-exact because Ping Pong Pan defaults to zero.\n'
           '  xfade[(size_t)i]=limit(param(19+i)+mod[(size_t)i]*param(49+i)+panMod[(size_t)i]\n'
           '                      +v.pingPongPan.tick(param(259+i)),-1.f,1.f);')
    original='  xfade[(size_t)i]=limit(param(19+i)+mod[(size_t)i]*param(49+i)+panMod[(size_t)i],-1.f,1.f);'
    assert dsp.count(pan)==1, 'Unexpected Ping Pong output pan wiring'
    dsp=dsp.replace(pan,original,1)
    # TEST0.2.48: only the three operator VCA calls gained an optional
    # gate-driven cycle. Normalize this exact block before the 0.2.47 audit;
    # any other modification still fails the historic DSP checksum.
    trigger_call = ('v.amp.tickTrigger(param(256+i)>0.5f,v.gate,\n'
                    '      opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),\n'
                    '      opSharedParam(40,i),opSharedParam(43,i),sampleRateHz)')
    previous_call = ('v.amp.tick(opSharedParam(34,i),opSharedParam(249,i),'
                     'opSharedParam(37,i),opSharedParam(40,i),'
                     'opSharedParam(43,i),sampleRateHz)')
    assert dsp.count(trigger_call)==1, 'Unreviewed TEST0.2.48 VCA DSP change'
    dsp=dsp.replace(trigger_call,previous_call,1)
    patches = {
      'v.amp.tick(opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),opSharedParam(40,i),opSharedParam(43,i),sampleRateHz)':
      'v.amp.tick(opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),opSharedParam(40,i),sampleRateHz)',
      'v.mod.tick(param(64+i),param(252+i),param(67+i),param(70+i),param(73+i),sampleRateHz)':
      'v.mod.tick(param(64+i),param(252+i),param(67+i),param(70+i),sampleRateHz)',
      'filterEnvelope.tick(param(118),param(255),param(119),param(120),param(121),sampleRateHz)':
      'filterEnvelope.tick(param(118),param(255),param(119),param(120),sampleRateHz)',
      '  const float pitch=arpBase+param(25+i)+param(28+i)/100.f+v.bend*param(91+i)\n'
      '    +mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.arpPitch\n'
      '    +v.drift*param(13+i)*0.50f;':
      '  const float pitch=arpBase+param(25+i)+param(28+i)/100.f+v.bend*param(91+i)+v.drift\n'
      '    +mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.arpPitch;',
      ' // Blend noise on the same sample the host changes its Character control,\n'
      ' // even at low oscillator frequency when neither LFSR clock advances.\n'
      ' const float noiseCharacter=limit(param(9),0.f,1.f);\n'
      ' const bool noiseCharacterChanged=noiseCharacter!=noiseCharacterLast;\n'
      ' noiseCharacterLast=noiseCharacter;\n': '',
      '    if(updated || (noiseCharacterChanged && sub==0))\n'
      '     v.noise=v.cleanNoiseValue*(1.f-noiseCharacter)+v.sidNoiseValue*noiseCharacter;':
      '    if(updated){\n'
      '     const float character=limit(param(9),0.f,1.f);\n'
      '     v.noise=v.cleanNoiseValue*(1.f-character)+v.sidNoiseValue*character;\n'
      '    }',
    }
    for new, legacy in patches.items():
        assert dsp.count(new)==1, 'Unreviewed live DSP alteration: '+new[:75]
        dsp=dsp.replace(new, legacy, 1)
    return dsp


def restore_test10_synth_routing(dsp: str) -> str:
    """Normalize only the independently tested TEST11 routing block for historical hashes."""
    import hashlib
    start=' const SynthRoutes routes'
    end=' for(int ch=0;ch<2;++ch){\n  const float filtered=processFilter'
    assert dsp.count(start)==1 and dsp.count(end)==1
    block=dsp[dsp.index(start):dsp.index(end,dsp.index(start))]
    assert hashlib.sha256(block.replace('bus<7','bus<6').encode()).hexdigest()=='77ca54bbe404eb5a2ab079f166e8a49dc5b528a2ecf19ee86ba508f4b488b812'
    dsp=dsp.replace(block,'',1)
    signature='void BiscotProcessor::renderOne(float& left,float& right,std::array<float,12>& stems){'
    assert dsp.count(signature)==1
    return dsp.replace(signature,signature.replace('float,12','float,8'),1)


def restore_test17_shared_pwm(dsp: str) -> str:
    """Normalize only the audited TEST18 common oscillator/noise dispatch."""
    new = '   const int source=(i+2)%3;\n   int shape=integer(param(22+i));\n   if(shape<8&&shape!=3&&param(270+i)>0.5f)shape=sidLiveNoiseWave(shape);\n   const int base=SidWaveCore::noiseTonalWave(shape);\n   double sample=waveCore.render(base,v.phase,\n      increments[(size_t)i]/oversample,widths[(size_t)i],v.noise,\n      param(5)>0.5f,ring[(size_t)i],sync[(size_t)i],\n      voices[(size_t)source].phase,increments[(size_t)source]/oversample);\n   if(shape==3||shape>=8){const auto settings=sidReadNoise([&](int f){return param(sidLiveNoiseFirst+3*f+i);});\n    const double noise=settings.transform(v.noise,std::uint32_t(v.sidNoiseSeed)^std::uint32_t(v.cleanNoiseSeed),v.noiseClock);\n    sample=shape==3?noise*settings.gain():settings.fuse(sample,noise);\n   }\n   accumulated[(size_t)i]+=sample;'
    old = '   const int source=(i+2)%3;\n   accumulated[(size_t)i]+=waveCore.render(integer(param(22+i)),v.phase,\n      increments[(size_t)i]/oversample,widths[(size_t)i],v.noise,\n      param(5)>0.5f,ring[(size_t)i],sync[(size_t)i],\n      voices[(size_t)source].phase,increments[(size_t)source]/oversample);'
    # TEST32.15: mixed noise shapes use the original tonal energy correction.
    bonus_new = '   const int shape=SidWaveCore::noiseTonalWave(integer(param(22+i)));\n   double bonus='
    bonus_old = '   const int shape=integer(param(22+i));\n   double bonus='
    assert dsp.count(bonus_new)==1
    dsp=dsp.replace(bonus_new,bonus_old,1)
    assert dsp.count(new)==1, "Unreviewed oscillator dispatch change"
    return dsp.replace(new, old, 1)
