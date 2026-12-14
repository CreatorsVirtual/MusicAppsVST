#include "PluginProcessor.h"
#include <cmath>
#include <cstdio>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static double estimateHz (const float* x, int n, double fs)
{   // zero crossings with linear interpolation
    double first=-1,last=-1; int count=0;
    for (int i=1;i<n;++i) if (x[i-1] < 0 && x[i] >= 0) { double t=i-1 + x[i-1]/(x[i-1]-x[i]); if(first<0) first=t; last=t; ++count; }
    return count>1 ? (count-1)*fs/(last-first) : 0;
}
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    int fails=0;
    for (double fs : {44100.0, 48000.0, 96000.0})
    for (int ch : {1, 2})
    for (int bs : {1, 37, 256, 2048})
    {
        std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
        p->setPlayConfigDetails (ch, ch, fs, bs);
        p->prepareToPlay (fs, bs);
        if (auto* r = p->getParameters()[0]) {} // touch
        const int total = (int)(fs*2.0); juce::AudioBuffer<float> buf (ch, bs); juce::MidiBuffer m;
        std::vector<float> out (total);
        double ph=0; const double f=452.0; // ~47 cents sharp of A4
        bool finite=true; float peak=0;
        for (int pos=0; pos<total; pos+=bs) {
            int n = std::min(bs,total-pos); buf.setSize(ch,n,false,false,true);
            for (int i=0;i<n;++i){ float s=0.5f*(float)std::sin(ph); ph+=2*M_PI*f/fs; for(int c=0;c<ch;++c) buf.setSample(c,i,s);}
            p->processBlock (buf, m);
            for (int i=0;i<n;++i){ float y=buf.getSample(0,i); if(!std::isfinite(y)) finite=false; peak=std::max(peak,std::abs(y)); out[(size_t)(pos+i)]=y; }
        }
        int start=total/2; double hz=estimateHz(out.data()+start,total-start,fs);
        bool ok = finite && peak<=1.0f && std::abs(hz-440.0)<3.0;
        if(!ok) ++fails;
        std::printf("fs=%6.0f ch=%d bs=%4d lat=%5d finite=%d peak=%.3f outHz=%.2f %s\n",fs,ch,bs,p->getLatencySamples(),finite,peak,hz, ok?"OK":"FAIL");
        juce::MemoryBlock st; p->getStateInformation(st);
        std::unique_ptr<juce::AudioProcessor> q (createPluginFilter()); q->setStateInformation(st.getData(),(int)st.getSize());
        juce::MemoryBlock st2; q->getStateInformation(st2); if(!(st==st2)){ std::printf("  state roundtrip mismatch\n"); ++fails; }
        p->releaseResources();
    }
    std::printf("FAILS=%d\n",fails); return fails;
}
