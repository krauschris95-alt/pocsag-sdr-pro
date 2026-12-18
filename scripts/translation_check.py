from pathlib import Path
import re,time,statistics

root=Path(__file__).resolve().parents[1]
lex={}
for row in (root/'android/app/src/main/assets/nl-fr.tsv').read_text(encoding="utf-8").splitlines():
    k,v=row.split('\t')
    assert k not in lex
    lex[k]=v
tokens=re.compile(r"(?i)(?:https?://|www\.)\S+|[\w’'-]+")
maxlen=max(len(k.split()) for k in lex)
starts={k.split()[0] for k in lex}
def translation(s):
    if len(s)>16384:return ''
    ms=list(tokens.finditer(s))
    words=[m.group().lower() for m in ms]
    i=tail=0
    out=[]
    while i<len(words):
        key=words[i]
        end=i
        fr=None
        if key in starts:
            for j in range(i,min(i+maxlen,len(words))):
                if j!=i and s[ms[j-1].end():ms[j].start()].strip():break
                phrase=' '.join(words[i:j+1])
                if phrase in lex:fr,end=lex[phrase],j
        if not fr and key in 'niet geen nooit zonder noch niets niemand onbevestigd mogelijk vermoedelijk'.split():return ''
        if fr and not (key=='brand' and end==i and i+1<len(words) and words[i+1][0].isdigit()):
            out.extend((s[tail:ms[i].start()],fr))
            tail=ms[end].end()
        if key in 'adres locatie straat laan rue avenue plein weg boulevard route'.split():break
        i=end+1
    return ''.join(out)+s[tail:] if out else ''
samples=[line.partition('\t')[::2] for line in (root/'tests/nl-fr.tsv').read_text(encoding='utf-8').splitlines()]
for original,expected in samples:
    assert translation(original)==expected,(original,translation(original),expected)
for k,v in lex.items():
    assert translation(k)==v,k
times=[]
for i in range(10000):
    t=time.perf_counter_ns()
    translation(samples[i%len(samples)][0])
    times.append((time.perf_counter_ns()-t)/1000)
print(len(lex),len(samples),'10000 synthetic, reference p95 us',sorted(times)[9499])