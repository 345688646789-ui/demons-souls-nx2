from pathlib import Path
import re, sys
src = Path(sys.argv[1]).read_text().splitlines()
funcs=[]
for i,l in enumerate(src):
    m=re.match(r'void (\w+_spu_func_([0-9A-F]+))\(', l)
    if m:
        funcs.append((int(m.group(2),16), i, m.group(1)))
by=sorted(funcs)
# bodies
bodies={}
for a,i,name in funcs:
    j=i+1
    body=[]
    while j < len(src) and not src[j].startswith('}'):
        if src[j].strip() and not re.fullmatch(r'loc_[0-9A-Fa-f]+:', src[j].strip()):
            body.append(src[j].strip())
        j+=1
    bodies[a]=body

DIR = re.compile(r'^(?:if \((.*)\) )?\{ SPU_DIRECT\(ctx, 0x([0-9A-Fa-f]+), \w+\); \}$')
CALL = re.compile(r'^(ctx->gpr\[0\] = spu_link\(0x[0-9A-Fa-f]+\); \{ int32_t _si = \(int32_t\)ctx->image_id; ctx->host_depth\+\+; \w+_spu_func_([0-9A-Fa-f]+)\(ctx\); )spu_drain_call\(ctx, (0x[0-9A-Fa-f]+)\); ctx->host_depth--; spu_img_restore\(ctx, _si\); \}$')

out=['void spu_0004_spu_region_00000000(spu_context* ctx) {']
problems=[]
for k,(a,i,name) in enumerate(by):
    body=list(bodies[a])
    nxt = by[k+1][0] if k+1 < len(by) else None
    synthetic=False
    if body:
        m=DIR.match(body[-1])
        if m and m.group(1) is None and nxt is not None and int(m.group(2),16)==nxt:
            synthetic=True
            body=body[:-1]
    # address of each remaining line
    addr=a
    for s in body:
        out.append(f'loc_{addr:08X}:')
        m=DIR.match(s)
        if m:
            tgt=int(m.group(2),16)
            cond=m.group(1)
            if cond:
                out.append(f'    if ({cond}) {{ SPU_RGOTO(ctx, 0x{tgt:X}u, x, loc_{tgt:08X}); }}')
            else:
                out.append(f'    goto loc_{tgt:08X};')
        else:
            cm=CALL.match(s)
            if cm:
                s2=cm.group(1)+f'spu_call_done(ctx, {cm.group(3)}, _si); }}'
                out.append('    '+s2)
            else:
                out.append('    '+s)
        addr += 4
    if nxt is not None and addr != nxt and not (body and ('trampoline' in body[-1] or 'SPU_RET' in body[-1] or 'return' in body[-1])):
        # gap is data or mismatch
        if addr != nxt:
            problems.append((hex(a), hex(nxt), hex(addr), len(body), synthetic))
out.append('}')
Path(sys.argv[2]).write_text('\n'.join(out)+'\n')
print('problems', len(problems))
for p in problems[:15]:
    print(p)
