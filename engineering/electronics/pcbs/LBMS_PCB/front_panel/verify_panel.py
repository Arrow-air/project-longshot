"""Cross-check FP154-D4 using Python 3 and kicad-cli 10. Run after extraction."""
from pathlib import Path
import collections, csv, hashlib, re, subprocess, tempfile, zipfile, xml.etree.ElementTree as ET

base = Path(__file__).resolve().parent
main = base.parent / 'kicad' / 'LBMS_PCB'
panel = base.parent / 'kicad_front_panel' / 'LBMS_FP'
fab = base / 'Manufacturing'
doc = base / 'Documentation'

def require(condition, description):
    if not condition:
        raise ValueError(description)
    print("PASS", description)

def rows(file):
    with file.open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f))

def nets(project, work):
    out = work / (project.stem + '.xml')
    subprocess.run(['kicad-cli','sch','export','netlist','--format','kicadxml',
                    '-o',str(out),str(project.with_suffix('.kicad_sch'))],check=True)
    return {e.get('ref')+'.'+e.get('pin'): n.get('name')
            for n in ET.parse(out).findall('nets/net') for e in n.findall('node')}

def components(file):
    return {k:v['LCSC Part #'] for v in rows(file) for k in v['Designator'].split(',')}

def check():
    with tempfile.TemporaryDirectory() as t:
        temp = Path(t)
        a,b = nets(main,temp),nets(panel,temp)
        u=ET.parse(temp/'LBMS_PCB.xml')
        for obj,cmd,ext,flags in [('sch','erc','.kicad_sch',[]),
            ('pcb','drc','.kicad_pcb',['--refill-zones','--all-track-errors','--schematic-parity'])]:
            subprocess.run(['kicad-cli',obj,cmd,'--severity-all','--exit-code-violations',
                *flags,'-o',str(temp/(cmd+'.rpt')),str(panel.with_suffix(ext))],check=True)
    require(len(b)==113, '113 electrical and anchor pads')
    harness=rows(doc/'Harness_A.csv')
    require({x['J801'] for x in harness}==set(map(str,range(1,11))) and
            all(x['J801']==x['J704'] and b['J801.'+x['J801']]==x['Circuit']
                and a['J704.'+x['J704']]==(x['Circuit'] if x['J704']!='10' else a['R702.2'])
                for x in harness), 'Harness A and both schematic pin assignments')
    fpc=rows(doc/'J703_FPC.csv')
    require(len(fpc)==24 and all((b['J703.'+r['FPC contact']].startswith('unconnected-')
             if r['Schematic signal']=='OPEN' else b['J703.'+r['FPC contact']]==r['Schematic signal'])
             for r in fpc), 'J703 contact table')
    require(b['U701.13']=='GND' and b['U701.10']==b['U701.16']=='+3V3_P'
            and b['U701.12']=='LED_LATCH' and b['U701.11']=='SPI_SCK'
            and b['U701.14']=='SPI_MOSI' and b['J703.8']=='GND',
            'U701 enable, clear, serial signals and four-wire display mode')
    for ch in range(4):
        r,d='R'+str(703+ch),'D'+str(705+ch)
        require(b[f'U701.{7-ch}']==b[r+'.1'] and b[r+'.2']==b[d+'.2']
                and b[d+'.1']=='GND',f'Q{7-ch} through {r} to {d}')
    require(b['J703.21']==b['C713.1'] and b['J703.23']==b['C711.1'],
            'VGH and VGL measurement nodes')
    pins={n.get('name'):int(e.get('pinfunction').split('_')[0][2:])
              for n in u.findall('nets/net') for e in n.findall('node')
              if e.get('ref')=='U401' and e.get('pinfunction','').startswith('IO')}
    driver=(base.parent/'firmware/longshot_button/longshot_panel.c').read_text()
    require(a['R406.1'].endswith('SPI_SCK_TX') and a['R406.2']=='SPI_SCK' and
            a['R407.1'].endswith('SPI_MOSI_TX') and a['R407.2']=='SPI_MOSI',
            'R406 and R407 in series between U401 and J704')
    mapping=dict(SCK=a['R406.1'], MOSI=a['R407.1'], EPD_CS='EPD_CS', DC='EPD_DC',
                 RESET_N='EPD_RST', BUSY='EPD_BUSY', STROBE='LED_LATCH',
                 ENABLE_P='PERIPH_EN', MISO='SPI_MISO', SD_CS='SD_CS')
    require(all(re.search(r'\b'+k+r'\s*=\s*'+str(pins[n])+r'\b',driver)
                for k,n in mapping.items()),'all ten panel service GPIOs match U401')
    for ext in ['gbl','gbp']:
        g=next((fab/'Gerber').glob('*.'+ext)).read_text()
        tools={int(i):(float(x),float(y)) for i,x,y in
               re.findall(r'%ADD(\d+)R,([0-9.]+)X([0-9.]+)\*%',g)}
        selected=False
        hits=[]
        tool=None
        for line in g.splitlines():
            if line.startswith(('%TO.P,J703,','%TO.C,J703*')): selected=True
            if line.startswith('%TD*%'): selected=False
            m=re.fullmatch(r'D(\d+)\*',line)
            if m: tool=int(m[1])
            m=re.fullmatch(r'X(\d+)Y(\d+)D03\*',line)
            if m and selected: hits.append((int(m[1]),int(m[2]),tools[tool]))
        dim=(1.3,0.3) if ext=='gbl' else (1.25,0.25)
        expected=[(12112500,41708539-i*500000,dim) for i in range(24)]
        expected.extend((8862500,y,(2.2,1.8)) for y in (43608539,28308539))
        require(sorted(hits)==sorted(expected),'J703 coordinates and 26 aperture sizes in '+ext)
    full=components(fab/'FP154_D4_BOM.csv')
    sub=components(fab/'JLC_Assembly/BOM.csv')
    xy=rows(fab/'FP154_D4_CPL.csv')
    require(len(full)==len(xy)==31 and set(full)=={x['Designator'] for x in xy}
            and collections.Counter(x['Layer'] for x in xy)=={'Top':5,'Bottom':26},
            '31 positions across both sides')
    require(sub==full and len(sub)==31 and full['J703']=='C506794' and all(full['D'+str(i)]=='C2986030' for i in range(705,709)) and full['L701']=='C38117' and
            all(re.fullmatch('C[0-9]+',v) for v in sub.values()) and
            rows(fab/'JLC_Assembly/CPL.csv')==xy,
            'all 31 placements including C506794, C2986030 and C38117')
    with zipfile.ZipFile(fab/'FP154_D4_Gerbers.zip') as archive:
        files=list(archive.namelist())
        require(len(files)==len(set(files))==11 and archive.testzip() is None and
                all(archive.read(k)==(fab/'Gerber'/k).read_bytes() for k in files),
                'nine plots and two drills match the archive')
    for t,count,tool in [('PTH',36,'0.300'),('NPTH',4,'2.250')]:
        drill=(fab/'Gerber'/('LBMS_FP-'+t+'.drl')).read_text()
        require(re.findall(r'^T[0-9]+C([0-9.]+)',drill,re.M)==[tool] and
                len(re.findall(r'^X',drill,re.M))==count,t+' hole count and diameter')

if __name__=='__main__':
    check()
