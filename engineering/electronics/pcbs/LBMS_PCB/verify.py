"""Check the critical Rev 49 pin assignments using a fresh KiCad netlist."""
import subprocess, tempfile, pathlib, xml.etree.ElementTree as ET
root=pathlib.Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    name=pathlib.Path(d)/'nets.xml'
    subprocess.run(['kicad-cli','sch','export','netlist','--format','kicadxml','-o',str(name),str(root/'kicad'/'LBMS_PCB.kicad_sch')],check=True)
    sch=ET.parse(name)
pins={i.get('ref')+'.'+i.get('pin'):n.get('name') for n in sch.findall('nets/net') for i in n}
refs={i.get('ref') for i in sch.findall('components/comp')}
assert len(refs)==466 and not refs.intersection({'R606','D602','C502','D501','D502','JP1','JP2'})
expected={
 'Net-(U507-A)':'R516.2 U507.1',
 'Net-(U506-A)':'R515.2 U506.1',
 'Net-(Q503-C)':'U507.3 Q503.3',
 '/BMS_SWITCH/SWITCHED_GATE_V':'U507.5 R510.1 R514.1 R518.1 R525.1 R528.1 R536.1 R540.1 R541.1',
 'BATT+':'D520.1 F16.2',
 'BATT+_S':'D516.3 D521.3',
 'Net-(Q204-D)':'Q204.3 U201.1',
 'Net-(Q203-D)':'Q203.3 U201.8',
 'GND':'U201.2 U201.3 U201.4 C204.2 C202.2',
 'Net-(U203A--IN_B)':'C204.1 R214.2 U203.3 U203.6',
 '3V3_SAFE':'U508.5 U509.5 U510.5 U511.8 U512.2 U512.7 U512.8 U513.2 U513.7 U513.8 U501.8 U201.6 U201.7 U203.8 R212.1 R215.1 C205.1 C202.1 U514.3 U515.3 U515.5 C540.1 C541.1 C503.2',
 '+5V':'U508.1 U508.3 C530.1 R515.1 R516.1',
 'PRECHARGE_ESP_SIGNAL':'U401.7 U511.1 U509.1 R552.1',
 'ESP_ENABLE_SIGNAL':'U401.6 U513.1 R553.1',
 'PC_DRIVE':'U511.3 U513.6 R511.1',
 'LATCH_RST':'U501.6 U510.2 U515.4',
 'TRIP_RAW':'D203.1 D204.1 D205.1 R505.2 U515.1',
 'POR_SAFE':'U514.2 U515.6',
 'G501':'R555.1',
 'Net-(R555-Pad2)':'R555.2 R556.1',
 'GATE_FB':'R556.2 R557.1 R558.1 C542.1 U101.41',
 'MAIN_SET':'U513.5 R501.2 U501.1',
 'PC_WINDOW':'U509.6 U512.1 U511.6',
 'PC_ARMED':'U512.5 U511.5',
 'PC_RELEASE':'U511.7 U512.6',
 'TRIP_OK':'U510.4 U511.2',
 'GND_CD':'JP402.1 C617.2 D604.3',
 'BATT-':'JP402.2 R543.1 D522.1 D516.1 D516.2 D521.1 D521.2 D523.2 R529.2',
 'Net-(F501-Pad2)':'F501.2 R530.1',
 '/BMS_SWITCH/PRECHARGE_MID':'R530.2 R529.1',
 'I_SENSE':'U201.5 R214.1 R554.1',
 'ISNS_ADC':'R554.2 U401.12 C543.1',
 'CHG_IN':'D523.1 R208.1 Q202.9',
 'VS_C0':'F0.2 R15.1',
 'Net-(F15-Pad1)':'R15.2 F15.1',
 'VS_C14':'R16.1',
 'Net-(F16-Pad1)':'R16.2 F16.1',
 '/BMS_AFE/ISNS_REF':'U101.47 R195.2 R196.1 C176.1',
 'Net-(U101-IPB)':'U101.64 R193.1',
 'Net-(U101-IMB)':'U101.63 R193.2',
 'LTC_CSB':'R194.1 U401.33',
 '/BMS_MCU_CAN/SPI_SCK_TX':'U401.17 R406.1',
 '/BMS_MCU_CAN/SPI_MOSI_TX':'U401.18 R407.1',
 'SPI_SCK':'R406.2 J704.3',
 'Net-(U604-VISOIN)':'U604.12 U604.19 C624.2 C625.2 C620.2 C621.2',
 '+5V_CAN':'U604.8 C613.2 C616.2',
 'Net-(CN1-Pad1)':'CN1.1 F0.1',
 '+3V3':'R194.2',
 '+3V3_P':'U604.6 C612.2 C614.2 R721.1 R722.1 R723.1 J702.4',
 'SD_CS':'R721.2 J702.2 U401.25',
 'SPI_MOSI':'R722.2 J702.3 R407.2',
 'SPI_MISO':'R723.2 J702.7 U401.24',
 'MOSFET_CONTROL_SIGNAL':'R313.1 U501.3 R403.2',
 '12V_GATE_V':'C538.1 C539.1 U506.6 U507.6',
 'PACK-':'F15.2 C538.2 C539.2 U506.4 U507.4 D520.2 D522.2',
 'VBAT_GATE':'R546.1',
 'PRECHARGE_SENSE':'U401.39 R544.2 R545.2',
 'HV_BUS_SENSE':'U401.38 R547.2 R548.2'}
for q,r,p,d in [(501,510,512,504),(504,514,517,505),(505,518,523,508),(507,525,527,510),(508,528,535,511),(509,536,537,514),(510,540,542,519)]:
    if q==501: expected['G501']+=' Q501.1 R510.2 R512.2 D504.2'; continue
    expected[f'Net-(Q{q}-G)']=f'Q{q}.1 R{r}.2 R{p}.2 D{d}.2'
for net,items in expected.items():
    for key in items.split():
        assert pins.get(key)==net, (key,pins.get(key),net)
print('PASS',len(refs),'components and',sum(len(i.split()) for i in expected.values()),'pin assignments')

checks={'C204': ['2n2 C0G', 'CGA3E2C0G1H222JT0Y0N'], 'D520': ['PTVS2-066C-H', 'PTVS2-066C-H'], 'D522': ['PTVS2-066C-H', 'PTVS2-066C-H'], 'R510': ['470Ω', '0402WGF4700TCE'], 'R514': ['470Ω', '0402WGF4700TCE'], 'R518': ['470Ω', '0402WGF4700TCE'], 'R525': ['470Ω', '0402WGF4700TCE'], 'R528': ['470Ω', '0402WGF4700TCE'], 'R536': ['470Ω', '0402WGF4700TCE'], 'R540': ['470Ω', '0402WGF4700TCE'], 'U201': ['INA241A3', 'INA241A3IDDFR']}
checks.update({r:['270','RC0603FR-07270RL'] for r in ['R515','R516']})
checks.update({'U514':['TLV810EA29DBZR']*2, 'U515':['SN74LVC1G97DBVR']*2})
checks.update({f'R{r}':['47k','0603WAF4702T5E'] for r in range(555,559)})
checks.update({f'C{r}':['100n','CC0603KRX7R9BB104'] for r in range(540,543)})
checks.update({"R209":["11k","0603WAF1102T5E"],"R529":["3.9Ω","SMW33R9JT"],"R530":["3.9Ω","SMW33R9JT"],"D523":["SMBJ64CA"]*2,"C543":["100n","CC0603KRX7R9BB104"]})
checks.update({f"R{r}":["10k","0603WAF1002T5E"] for r in (721,722,723)})
checks.update({f'D{r}':['SMF13CA']*2 for r in (504,505,508,509,510,511,514,519)})
checks.update({r:['2R2 5%','CMB02070X2208JB200'] for r in ('R15','R16')})
checks.update({r:['0.5A','0466.500NRHF'] for r in ('F15','F16')})
checks.update({r:['10k 0.1%','ERA3AEB103V'] for r in ('R195','R196')})
checks.update({r:['100nF','CC0402KRX7R7BB104'] for r in ('C612','C613','C624')})
checks.update({r:['10nF','CC0402KRX7R9BB103'] for r in ('C614','C625')})
checks.update({r:['33','0402WGF330JTCE'] for r in ('R406','R407')})
checks.update({'C314':['1u','CL10A105KB8NNNC'],'C176':['2.2uF','CL10A225KO8NNNC'],'R193':['100','0402WGF1000TCE'],'R194':['10k','0603WAF1002T5E']})
checks.update({f'CN{r}':['WAFER-GH1.25-7PWB']*2 for r in (1,2,3,4)})
checks.update({"R524":["20","RC0603FR-0720RL"], "J35":["ET60S-D06-0-00-D06-L-V1-S"]*2})
checks.update({r:["IPT020N13NM6ATMA1"]*2 for r in ("Q201","Q202")})
checks["R208"]=["200k","HV03WAF2003T5E"]   # 200 V type, up to 117 V stand across it
for ref,values in checks.items():
    i=sch.find("components/comp[@ref='%s']"%ref)
    assert [i.findtext('value'),i.findtext("fields/field[@name='MPN']")]==values, ref
print('PASS',len(checks),'component values and manufacturer part numbers')

import hashlib,json
def board(rev):
    return json.loads((root/'analysis'/rev/'geometry.json').read_text())
a,b=board('rev23'),board('rev49')
assert b['sha256']==hashlib.sha256((root/'kicad/LBMS_PCB.kicad_pcb').read_bytes()).hexdigest(), 'Re-extract geometry after board changes'
assert any(t[0]=='G501' for t in b['gates']) and any(t[0]=='GATE_FB' for t in b['gates'])
for n in b['nets']:
    old,new=a['nets'][n],b['nets'][n]
    def other(lst):return sorted(p for p in lst if p[0] not in ('D520','D522','D523','JP1','JP2','F15','F16','R529','R530','D504','D505','D508','D509','D510','D511','D514','D519','R512','R517','R523','R527','R535','R537','R542'))
    assert other(old['pads'])==other(new['pads'])
    tvs={('D520','1'):('BATT+',191.755,146.4,1.19,4.93),('D520','2'):('PACK-',195.57,146.4,5.04,4.93),('D522','1'):('BATT-',246.18,135.18,4.93,1.19),('D522','2'):('PACK-',246.18,138.995,4.93,5.04)}
    for (ref,num),(nn,x,y,w,h) in tvs.items():
        if n!=nn:continue
        pad,=[p for p in new['pads'] if p[:2]==[ref,num]]
        assert pad[2:6]==[x,y,0,[5]]
        xs,ys=zip(*pad[6][0][0])
        assert abs(max(xs)-min(xs)-w)<.00001 and abs(max(ys)-min(ys)-h)<.00001
    assert all(any(layer) for layer in new['fill'] if layer)
    assert len(new['vias'])=={'PACK-':140,'BATT+':96,'BATT-':85,'BATT+_S':122}[n]
    if n in ('PACK-','BATT+'):
        assert sum(p[0].startswith('PAD') and p[4]==.4 for p in new['pads'])=={'PACK-':189,'BATT+':172}[n]
    if n=='PACK-':
        line=[v for v in new['vias'] if 198<v[0]<243 and 141.2<v[1]<142.5]
        assert len(line)==26 and all(v[1:]==[141.5,.3,.6] for v in line)
print('PASS board hash, four power nets, extracted gate geometry, 361 contact drills and 26 aligned PACK- vias')

latch_path={
 'MOSFET_CONTROL_SIGNAL':'U501.2 R513.1 R507.2',
 'Net-(Q503-B)':'R513.2 Q503.1',
 'Net-(Q303-B)':'R312.2 R313.2 R314.1 Q303.1',
 'Net-(Q303-C)':'R311.2 Q303.2',
 'Net-(D303-A)':'R310.2 R311.1 Q302.1 D303.2',
 'VBAT_GATE':'Q302.3 R508.2 R509.2',
 'GATE_PWR_EN':'R312.1 U401.11',
 'LATCH_OFF':'U401.26 D205.2 R218.1',

 'Net-(U501-1Y)':'U501.5 U501.7',
 'VBAT_SW':'U301.2 R301.1 Q301.3 Q302.2',
 'Net-(U301-EN/UVLO)':'U301.3 R301.2 R302.1 C304.1',
 'Net-(U401-IO3)':'U401.15 R403.1',
 'GND':'R314.2 R505.1 R507.1 R218.2 U514.1 U515.2 R557.2 R558.2 C540.2 C541.2 C542.2 U501.4 NT201.2',
 'PACK-':'NT201.1',
 '+5V':'U302.1 U302.3 L301.2 TP301.1',
 '+3V3':'U302.5 U401.2 C311.1',
 '12V_GATE_V':'D515.1 D518.1 C525.2 C526.2'
}
for net,nodes in latch_path.items():
 for node in nodes.split():
  assert pins[node]==net,(node,pins[node],net)
for ref,val in {'R505':'10kΩ','R218':'100k','R312':'100k','R313':'100k','R314':'100k','R301':'4M7','R302':'200k','C304':'10n','R403':'10k','U501':'SN74LVC2G02DCUR','U510':'SN74LVC1G14DBVR','U508':'RT9080-33GJ5'}.items():
 assert sch.find("components/comp[@ref='%s']"%ref).findtext('value')==val,ref
print('PASS',sum(len(n.split())for n in latch_path.values()),'additional pin assignments and 12 supply / latch values')

import csv
with open(root/'docs/pin_map.csv',encoding='utf-8-sig') as file:
 assert {r['Ref.pin']:r['Net'] for r in csv.DictReader(file)} == pins
print('PASS all',len(pins),'pin assignments compared to Rev 49 released map')
for name in ['DRC','DRC_refill']:
 data=(root/'docs'/(name+'.rpt')).read_text()
 for key in ['unconnected pads','Footprint errors']:
  assert 'Found 0 '+key in data
 # the In2 sliver warning of earlier revisions is gone, see docs/LBMS_Rev47_Changes.md
 found=[l for l in data.splitlines() if l.startswith('[')]
 assert found==[],found
assert 'Errors 0  Warnings 0' in (root/'docs/ERC.rpt').read_text()
print('PASS stored DRC and ERC report counts. Run KiCad again for changed designs.')
with open(root/'analysis/rev36/summary.csv') as file:
 rows={r['case']:float(r['board_W']) for r in csv.DictReader(file)}
assert len(rows)==101 and abs(rows['nom150']-14.18910417)<.001 and abs(rows['nom80']-4.03601185)<.001
print('PASS 101 DC cases of Rev 36, reference loss at 80 and 150 A. Rev 39 opened the PACK- copper in front of the MOSFETs, see analysis/rev39')
h=root/'analysis/reset_gate'
with open(h/'pads.csv') as file:
 for row in csv.DictReader(file):
  assert pins[row['ref.pin']]==row['net'].replace('{slash}','/'),row
with open(h/'logic.csv') as file:
 states=list(csv.DictReader(file))
 assert len(states)==16
 for row in states:
  r,t,s,q,y,ok,n,inv,bad=map(int,row.values())
  assert y==r|t and ok==1-y and bad==s&y
  assert n==(int(q or s) if not y else 0)
print('PASS measurement map and all 16 static reset cases')

import zipfile
a=root/'manufacturing'
def rows_in(file):
 with file.open(encoding='utf-8-sig')as f:return list(csv.DictReader(f))
r=rows_in(a/'CPL.csv')
bom=[n for i in rows_in(a/'BOM.csv') for n in i['Designator'].split(',')]
assert len(r)==len(bom)==len(set(bom))==443
assert set(bom)=={i['Designator'] for i in r}=={i['Ref'] for i in rows_in(root/'docs/placement_review.csv')}
assert {i['Ref']for i in rows_in(a/'Separate_sourcing.csv')}=={'J35'}
u=json.loads((root/'analysis/charge/rev49.json').read_text())
assert u['sha256']==b['sha256']
with zipfile.ZipFile(a/'LBMS_Rev49_Gerber.zip')as z:
 assert len(z.namelist())==15 and z.testzip() is None
 dr=z.read('LBMS_PCB.drl').decode().split('\nT3\n')[1].split('\nT4\n')[0]
 job=json.loads(z.read('LBMS_PCB-job.gbrjob'))
 assert [l['Thickness']for l in job['MaterialStackup'] if l['Type']=='Copper']==[.07,.061,.061,.061,.061,.07]
 v=rows_in(root/'docs/F201_vias.csv')
 assert len(v)==20
 for row in v:
  x,y=map(float,(row['X_new_mm'],row['Y_new_mm']))
  assert f'X{x}Y-{y}\n' in dr
  assert [x,y,.5,.9] in u['nets']['Net-(Q201-D)']['vias']
print('PASS BOM, CPL, Gerber archive, 6 copper thicknesses and 20 F201 drills')

for ref in ['D520','D522']:
 assert sch.find("components/comp[@ref='%s']/fields/field[@name='LCSC']"%ref).text=='C6630092'
 assert next(x for x in rows_in(a/'BOM.csv') if ref in x['Designator'].split(','))['LCSC Part #']=='C6630092'
print('PASS TVS geometries, assignments and supply codes')

with zipfile.ZipFile(a/'LBMS_Rev49_Gerber.zip')as z:
 drill=z.read('LBMS_PCB.drl').decode().split('\nT1\n')[1].split('\nT2\n')[0]
 assert len([l for l in drill.splitlines() if l.startswith('X')])==1172
 with (root/'docs/Balancing_Vias.csv').open(encoding='utf-8-sig')as f:
  vr=list(csv.DictReader(f,delimiter=';'))
 assert len(vr)==14
 for row in vr:
  x,y,t=[float(row[k].replace(',','.'))for k in ('X_mm','Y1_mm','Y2_mm')]
  assert all(f'X{x}Y-{v}\n' in drill for v in (y,t))
 assert 'rev 49' in z.read('LBMS_PCB-In2_Cu.g2').decode()
print('PASS 28 balancing GND drill coordinates and Rev 49 Gerber identification')

prior={r['Ref.pin']:r['Net'] for r in rows_in(root/'docs/history/Rev36/pin_map.csv')}
assert len(prior)==1370 and len(pins)==1402
assert {p for p in prior if pins.get(p)!=prior[p]}=={'CN1.1','F0.1','JP1.1','JP1.2','JP2.1','JP2.2','R529.1','R530.2','U101.47','U101.63','U101.64','U401.17','U401.18'}
pos={r['Designator']:r for r in rows_in(a/'CPL.csv')}
for i,typ in enumerate(['MAIN','CHG'],1):
    r,c,t='R19'+str(i),'C19'+str(i),'RT10'+str(i)
    assert {k for k,v in pins.items() if v=='/BMS_AFE/NTC_'+typ}=={r+'.2',c+'.1',t+'.1','U101.'+str(41+i)}
    assert pins[t+'.2']==pins[c+'.2']=='GND' and pins[r+'.1']=='VREF2'
    assert [float(pos[t][key]) for key in ['Mid X','Mid Y']]==[220.0 if i==1 else 196.05,-139.95] and pos[t]['Layer']=='Top'
    for ref,mpn,code in [(r,'RT0603BRD0733KL','C705768'),(t,'NCU15XH103F6SRC','C333993'),(c,'CC0603KRX7R9BB104','C14663')]:
        entry=next(k for k in rows_in(a/'BOM.csv') if ref in k['Designator'].split(','))
        assert entry['Comment']==mpn and entry['LCSC Part #']==code
        for key,val in [('MPN',mpn),('LCSC',code)]:
            assert sch.find("components/comp[@ref='%s']/fields/field[@name='%s']"%(ref,key)).text==val
print('PASS both MOSFET channels, six added components and 1,357 pin assignments kept from Rev 36')
