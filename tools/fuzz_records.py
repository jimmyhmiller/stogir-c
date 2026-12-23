#!/usr/bin/env python3
"""
Random programs that hand records about by their value, against the system's compiler.

    fuzz_records.py [--cc OUT/stogir-cc] [--other gcc] [--count N] [--start SEED] [--jobs N]

Each program is two files whose functions call each other with records of every size and layout
(packed and over-aligned ones too) between other arguments, and give them back. The two compilers
each make both files, and every mix of the four objects must print what the other compiler's own two
do: a record passed or laid out otherwise than the convention says shows where the files meet.
"""

import argparse
import concurrent.futures
import os
import random
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
options.add_argument("--cc", default=os.path.join(ROOT, "out", "bin", "stogir-cc"))
options.add_argument("--other", default=shutil.which("gcc") or shutil.which("clang"))
options.add_argument("--count", type=int, default=500)
options.add_argument("--start", type=int, default=0)
options.add_argument("--jobs", type=int, default=4)
options = options.parse_args()
CC, OTHER = options.cc, options.other
W = tempfile.mkdtemp(prefix="records-")

T=['char','unsigned char','short','unsigned short','int','unsigned','long','unsigned long','float','double']
def gen(seed):
    r=random.Random(seed); ns=r.randint(1,4); st=[]; h='#include <stdio.h>\n#include <string.h>\ntypedef unsigned long U;\nextern U sum;\nextern void *volatile leaked;\n'
    for i in range(ns):
        kind=r.choice(['same','mix','mix','array']); n=r.choice([1,3,5,6,7,8,9,10,13,16]); fs=[]
        one=r.choice(T)
        for k in range(n):
            t=one if kind=='same' else r.choice(T); a=r.choice([0,0,0,2,3,5]) if kind=='array' else 0
            fs.append((t,f'f{k}',a))
        al=r.choice(['','','','','__attribute__((aligned(16)))','__attribute__((packed))'])
        h+=f'typedef struct {al} {{'+' '.join(f'{t} {f}{f"[{a}]" if a else ""};' for t,f,a in fs)+f'}} S{i};\n'; st.append(fs)
    def lv(i,v):
        t,f,a=r.choice(st[i]); return f'{v}.{f}'+(f'[{r.randrange(a)}]' if a else ''),t
    nf=r.randint(3,7); sig=[]
    for k in range(nf):
        ps=[('S',r.randrange(ns)) if r.random()<.6 else ('V',r.choice(T)) for _ in range(r.randint(1,9))]
        if not any(p[0]=='S' for p in ps): ps[0]=('S',r.randrange(ns))
        sig.append((r.choice([None,None]+list(range(ns))),ps))
    def head(k):
        ret,ps=sig[k]; return (f'S{ret}' if ret is not None else 'U')+f' g{k}(int d'+''.join(f', S{p[1]} p{j}' if p[0]=='S' else f', {p[1]} p{j}' for j,p in enumerate(ps))+')'
    h+=''.join(head(k)+';\n' for k in range(nf))
    for i in range(ns): h+=f'static inline __attribute__((always_inline)) S{i} mk{i}(U x) {{ S{i} s; '+' '.join((f'for (int i=0;i<{a};i++) s.{f}[i]=({t})(int)((x*{r.randint(3,999)}+i)%113);' if a else f's.{f}=({t})(int)((x*{r.randint(3,999)}+{k})%113);') for k,(t,f,a) in enumerate(st[i]))+' return s; }\n'
    for i in range(ns): h+=f'static {r.choice(["inline","__attribute__((noinline))"])} U of{i}(S{i} s) {{ U h=7; '+' '.join((f'for (int i=0;i<{a};i++) h=h*31+(U)(long)s.{f}[i];' if a else f'h=h*31+(U)(long)s.{f};') for t,f,a in st[i])+' return h; }\n'
    bodies=[]
    for k in range(nf):
        ret,ps=sig[k]; b=head(k)+' {\n  U h=d;\n  S0 *kept=0; (void)kept;\n'
        recs=[(p[1],f'p{j}') for j,p in enumerate(ps) if p[0]=='S']; vals=[f'p{j}' for j,p in enumerate(ps) if p[0]=='V']
        for j,v in enumerate(vals): b+=f'  h=h*17+(U)(long){v};\n'
        for q in range(r.randint(1,3)): i=r.randrange(ns); b+=f'  S{i} l{q}'+r.choice([f'=mk{i}(h+{q})',f'; memset(&l{q},0,sizeof l{q})',f'=mk{i}({q})'])+';\n'; recs.append((i,f'l{q}'))
        def arg(p):
            if p[0]=='V': return r.choice(['h%100','d',str(r.randint(0,99))])
            c=[v for i,v in recs if i==p[1]]; return r.choice(c) if c and r.random()<.75 else f'mk{p[1]}(h)'
        for q in range(r.randint(2,9)):
            w=r.random(); i,v=r.choice(recs)
            if w<.3: e,t=lv(i,v); b+=f'  {r.choice(["","if (h&1) ","if (d>1) "])}{e}=({t})(int)((h+{q})%{r.randint(2,120)});\n'
            elif w<.4: e,t=lv(i,v); b+=f'  h+=(U)(long){e}*{r.randint(1,50)};\n'
            elif w<.5:
                same=[x for x in recs if x[0]==i]; b+=f'  {v}={r.choice(same)[1]};\n'
            elif w<.6: b+=f'  h^=of{i}({v});\n'
            elif w<.65: b+=f'  {{ S{i} *z=&{v}; sum+=(U)(long)z->{st[i][0][1]}{"[0]" if st[i][0][2] else ""}; leaked=z; }}\n'
            elif w<.7: b+=f'  for (int i=0;i<3;i++) {{ {lv(i,v)[0]}+=1; h=h*3+of{i}({v}); }}\n'
            else:
                g=r.randrange(nf); c=f'g{g}(d-1'+''.join(', '+arg(p) for p in sig[g][1])+')'; rr=sig[g][0]
                if rr is None: b+=f'  if (d>0) h=h*13+{c};\n'
                else:
                    same=[x for x in recs if x[0]==rr]
                    b+=f'  if (d>0) {r.choice(same)[1]}={c};\n' if same and r.random()<.6 else f'  if (d>0) h+=of{rr}({c});\n'
        for i,v in recs: b+=f'  h=h*7+of{i}({v});\n'
        b+='  sum=sum*5+h;\n'
        b+=(f'  return h;\n' if ret is None else '  return '+(r.choice([v for i,v in recs if i==ret]) if any(i==ret for i,v in recs) else f'mk{ret}(h)')+';\n')+'}\n'; bodies.append(b)
    m='U sum;\nvoid *volatile leaked;\nint main(void) {\n'
    for q in range(6):
        g=r.randrange(nf); m+=f'  {"sum+=" if sig[g][0] is None else ""}g{g}(2'+''.join(f', mk{p[1]}({r.randint(0,99)})' if p[0]=='S' else f', {r.randint(0,99)}' for p in sig[g][1])+');\n'
    return h+''.join(bodies[::2]), h+''.join(bodies[1::2])+m+'  printf("%lx\\n",sum);\n  return 0;\n}\n'
def run(a,t=20):
    try: p=subprocess.run(a,capture_output=True,text=True,timeout=t); return p.returncode,p.stdout,p.stderr
    except subprocess.TimeoutExpired: return 'timeout','',''
def one(seed):
    a,b=gen(seed); d=f'{W}/{seed}'; os.makedirs(d,exist_ok=True); 
    for n,s in(('a',a),('b',b)): open(f'{d}/{n}.c','w').write(s)
    r=random.Random(seed); lv=r.choice(['-O0','-O1','-O2','-O2','-O3','-Os','-Oz']); bad=[]
    for n in 'ab':
        e=run([OTHER,'-O1','-w','-fwrapv','-c',f'{d}/{n}.c','-o',f'{d}/{n}g.o'],60)
        if e[0]: return seed,['the other compiler: '+e[2][:300]]
        e=run([CC,lv,'-w','-fwrapv','-c',f'{d}/{n}.c','-o',f'{d}/{n}o.o'],60)
        if e[0]: return seed,[f'{lv} does not compile: '+e[2][-300:]]
    want=None
    for x,y in('gg','oo','og','go'):
        e=run([OTHER,f'{d}/a{x}.o',f'{d}/b{y}.o','-o',f'{d}/p']); 
        if e[0]: return seed,['link '+e[2][:200]]
        e=run([f'{d}/p'])
        if x+y=='gg':
            want=e
            if e[0]: return seed,['skip']
        elif e[:2]!=want[:2]: bad.append(f'{lv} {x}{y}: {e[0]} {e[1].strip()} not {want[1].strip()}')
    return seed,bad

wrong = skipped = 0
with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
    for seed, faults in pool.map(one, range(options.start, options.start + options.count)):
        if faults == ["skip"]:
            skipped += 1
        elif faults:
            wrong += 1
            print(f"seed {seed}: " + "; ".join(faults[:3]), flush=True)
print(f"{options.count} programs, {skipped} skipped, {wrong} wrong; they are in {W}")
sys.exit(1 if wrong else 0)
