"""Compare the schematic's wiring with a list written by hand from the datasheets.

Run from this folder:  python3 check_wiring.py [path to kicad-cli]
It exports a netlist with kicad-cli, then checks that every group below is
one net and that no two groups share a net. It changes nothing in the project.
"""
import os, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

here = os.path.dirname(os.path.abspath(__file__))
cli = sys.argv[1] if len(sys.argv) > 1 else '/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli'
with tempfile.TemporaryDirectory() as tmp:
    out = os.path.join(tmp, 'n.xml')
    subprocess.run([cli, 'sch', 'export', 'netlist', '--format', 'kicadxml', '-o', out,
                    os.path.join(here, '..', 'photoframe.kicad_sch')], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    root = ET.parse(out).getroot()
nets, pin2 = {}, {}
for n in root.find('nets'):
    nm = n.get('name')
    nets[nm] = {(x.get('ref'), x.get('pin')) for x in n}
    for x in n:
        pin2[(x.get('ref'), x.get('pin'))] = nm

# ESP32-P4 pin numbers: ESP32-P4 datasheet v0.7 (chip revision v3.x), table 2-1
P = {
    'GPIO1': '1', 'GPIO2': '2', 'GPIO3': '3', 'GPIO4': '4', 'GPIO5': '5', 'GPIO6': '6',
    'GPIO7': '7', 'GPIO8': '8', 'VDD_LP': '9', 'GPIO9': '10', 'GPIO10': '11', 'GPIO11': '12',
    'GPIO12': '13', 'GPIO13': '14', 'GPIO14': '15', 'GPIO15': '16', 'GPIO16': '17', 'GPIO17': '18',
    'GPIO18': '19', 'GPIO19': '20', 'VDD_IO_0': '21', 'GPIO20': '22', 'GPIO21': '23', 'GPIO22': '24',
    'GPIO23': '25', 'VDD_HP_0': '26', 'FLASH_CS': '27', 'FLASH_Q': '28', 'FLASH_WP': '29', 'VDD_FLASHIO': '30',
    'FLASH_HOLD': '31', 'FLASH_CK': '32', 'FLASH_D': '33', 'DSI_REXT': '34', 'DSI_DATAP1': '35', 'DSI_DATAN1': '36',
    'DSI_CLKN': '37', 'DSI_CLKP': '38', 'DSI_DATAP0': '39', 'DSI_DATAN0': '40', 'VDD_MIPI_DPHY': '41', 'VDD_USBPHY': '51',
    'GPIO24': '52', 'GPIO25': '53', 'VDD_HP_1': '54', 'GPIO26': '55', 'GPIO27': '56', 'GPIO28': '57',
    'GPIO29': '58', 'VDD_PSRAM_0': '59', 'GPIO30': '60', 'GPIO31': '61', 'VDD_IO_4': '62', 'GPIO32': '63',
    'GPIO33': '64', 'GPIO34': '65', 'GPIO35': '66', 'VDD_PSRAM_1': '67', 'GPIO36': '68', 'GPIO37': '69',
    'GPIO38': '70', 'VDDO_FLASH': '71', 'VDDO_PSRAM': '72', 'VDDO_3': '73', 'VDDO_4': '74', 'VDD_LDO': '75',
    'VDD_HP_2': '76', 'VDD_DCDCC': '77', 'FB_DCDC': '78', 'EN_DCDC': '79', 'GPIO39': '80', 'GPIO40': '81',
    'GPIO41': '82', 'GPIO42': '83', 'GPIO43': '84', 'VDD_IO_5': '85', 'GPIO44': '86', 'GPIO45': '87',
    'GPIO46': '88', 'GPIO47': '89', 'GPIO48': '90', 'VDD_HP_3': '91', 'GPIO49': '92', 'GPIO50': '93',
    'GPIO51': '94', 'GPIO52': '95', 'VDD_IO_6': '96', 'GPIO53': '97', 'GPIO54': '98', 'XTAL_N': '99',
    'XTAL_P': '100', 'VDD_ANA': '101', 'VDD_BAT': '102', 'CHIP_PU': '103', 'GPIO0': '104',
}
u=lambda name:('U201',P[name])
# expected groups, written by hand from the datasheets and reference schematics
E=[
('USB D+ connector',[('J101','A6'),('J101','B6'),('U101','1')]),
('USB D- connector',[('J101','A7'),('J101','B7'),('U101','3')]),
('USB D+ board',[('U101','6'),('R204','2')]),('USB D- board',[('U101','4'),('R205','2')]),
('GPIO25 is D+',[u('GPIO25'),('R204','1')]),('GPIO24 is D-',[u('GPIO24'),('R205','1')]),
('CC1',[('J101','A5'),('R101','1')]),('CC2',[('J101','B5'),('R102','1')]),
('VBUS',[('J101',p) for p in ('A4','A9','B4','B9')]+[('F101','1')]),
('5V',[('F101','2'),('J602','1'),('D101','1'),('U102','3'),('U501','5'),('L501','1'),('U101','5'),('R103','1')]),
('EN 3V3',[('U102','5'),('R103','2')]),('SW 3V3',[('U102','2'),('C105','2'),('L101','1')]),('BST',[('U102','6'),('C105','1')]),
('FB 3V3',[('U102','4'),('R104','2'),('R105','1')]),
('3V3',[('L101','2'),('R104','1'),('U103','1'),('U103','3'),('U202','4'),('U301','3'),('Q401','2'),('J501','2'),('J601','1'),('R607','1'),('R608','1')]+[u(x) for x in ('VDD_LP','VDD_IO_0','VDD_IO_4','VDD_IO_6','VDD_ANA','VDD_BAT','VDD_DCDCC','VDD_LDO','VDD_USBPHY')]),
('1V8',[('U103','5'),('J501','3')]),
('VDD_HP',[('L201','2'),('R206','1'),('C234','1')]+[u('VDD_HP_%d'%i) for i in range(4)]),
('EN_DCDC',[u('EN_DCDC'),('U202','1')]),('FB_DCDC',[u('FB_DCDC'),('U202','5'),('R206','2'),('R207','1'),('C234','2')]),('SW core',[('U202','3'),('L201','1')]),
('FLASH supply',[u('VDDO_FLASH'),u('VDD_FLASHIO'),('U203','8'),('R208','1')]),
('CS',[u('FLASH_CS'),('U203','1'),('R208','2')]),('CK',[u('FLASH_CK'),('U203','6')]),('D',[u('FLASH_D'),('U203','5')]),('Q',[u('FLASH_Q'),('U203','2')]),('WP',[u('FLASH_WP'),('U203','3')]),('HOLD',[u('FLASH_HOLD'),('U203','7')]),
('PSRAM',[u('VDDO_PSRAM'),u('VDD_PSRAM_0'),u('VDD_PSRAM_1')]),('MIPI',[u('VDDO_3'),u('VDD_MIPI_DPHY')]),
('SD IO',[u('VDDO_4'),u('VDD_IO_5')]+[('R%d'%i,'1') for i in range(410,415)]),
('XP',[u('XTAL_P'),('R201','2')]),('XN',[u('XTAL_N'),('R202','2')]),('XIN',[('R201','1'),('Y201','1'),('C237','1')]),('XOUT',[('R202','1'),('Y201','3'),('C238','1')]),
('CHIP_PU',[u('CHIP_PU'),('R209','2'),('C239','1'),('TP206','1')]),('BOOT',[u('GPIO35'),('R210','2'),('SW201','1')]),('IO36',[u('GPIO36'),('R212','2')]),('BTN2',[u('GPIO9'),('R211','2'),('SW202','1')]),
('LED',[u('GPIO22'),('R213','1')]),('LEDA',[('R213','2'),('D201','2')]),('REXT',[u('DSI_REXT'),('R203','1')]),
('TXD',[u('GPIO37'),('TP207','1')]),('RXD',[u('GPIO38'),('TP208','1')]),
('C6 EN',[u('GPIO54'),('U301','8'),('R307','2'),('C303','1')]),('C6 IO2',[u('GPIO6'),('U301','5')]),('C6 RXD',[u('GPIO28'),('U301','30')]),('C6 TXD',[u('GPIO29'),('U301','31')]),('C6 IO9',[u('GPIO30'),('U301','23'),('R309','2')]),('C6 IO8',[('U301','22'),('R308','2')]),
('SD_PWR',[u('GPIO21'),('R408','1')]),('gate',[('R408','2'),('Q401','1'),('R407','1'),('C401','1')]),('SD_VDD',[('Q401','3'),('J401','4'),('R409','1'),('C402','1')]),
('CD',[u('GPIO10'),('J401','10'),('R415','2')]),('WPsw',[u('GPIO11'),('J401','11'),('R416','2')]),
('BL',[u('GPIO26'),('U501','4'),('R509','1')]),('RST',[u('GPIO27'),('R507','1')]),('RST18',[('R507','2'),('R508','1'),('J501','5')]),
('SW led',[('L501','2'),('U501','1'),('D501','2')]),('LED+',[('D501','1'),('C503','1'),('C504','1'),('J501','39'),('J501','40')]),('LED-',[('J501','31'),('J501','32'),('U501','3'),('R510','1'),('R511','1')]),
('Screen SDA',[u('GPIO7'),('J601','2'),('R607','2')]),('Screen SCL',[u('GPIO8'),('J601','3'),('R608','2')]),
('GND',[('J501',str(i)) for i in (4,7,10,13,16,19,22,25,30)]+[('J601',str(i)) for i in (4,7,10,13,16,19,22)]+[('J601','MP'),('J602','4'),('J602','MP')]+[('J501','MP'),('U201','105'),('U102','1'),('U103','2'),('U202','2'),('U203','4'),('U301','1'),('U301','53'),('U501','2'),('J401','3'),('J401','6'),('J401','SH'),('J101','A1'),('J101','SH'),('R101','2'),('R102','2'),('R105','2'),('R207','2'),('R203','2'),('D101','2'),('D201','1'),('R508','2'),('R510','2'),('R409','2'),('Y201','2'),('Y201','4'),('SW201','2'),('SW202','2'),('D401','3'),('D401','8'),('D402','3'),('U101','2')]),
]
# SDIO to the C6: module datasheet pin table, P4 side as on the Waveshare schematic
for g,(c6,rr,s) in {19:('24','R301','CMD'),18:('25','R302','CLK'),14:('26','R303','D0'),15:('27','R304','D1'),16:('28','R305','D2'),17:('29','R306','D3')}.items():
    E+= [('C6 '+s+' P4',[u('GPIO%d'%g),(rr,'2')]),('C6 '+s+' mod',[(rr,'1'),('U301',c6)])]
for s,rr in (('CMD','R310'),('D0','R311'),('D1','R312'),('D2','R313'),('D3','R314')):
    g={'CMD':19,'D0':14,'D1':15,'D2':16,'D3':17}[s]; E.append(('pull '+s,[u('GPIO%d'%g),(rr,'2')]))
# SD slot 0: guidelines table 7, card pins from SD-101 drawing
for s,(g,rr,pin,esd,pu) in {'CLK':(43,'R401','5',('D401','1'),None),'CMD':(44,'R402','2',('D401','2'),'R410'),'D0':(39,'R403','7',('D401','4'),'R411'),'D1':(40,'R404','8',('D401','5'),'R412'),'D2':(41,'R405','9',('D402','1'),'R413'),'D3':(42,'R406','1',('D402','2'),'R414')}.items():
    E+= [('SD '+s+' chip',[u('GPIO%d'%g),(rr,'1')]+([(pu,'2')] if pu else [])),('SD '+s+' card',[(rr,'2'),('J401',pin),esd])]
for s,(p4,rr,pin) in {'CLKP':('DSI_CLKP','R501','15'),'CLKN':('DSI_CLKN','R502','14'),'D0P':('DSI_DATAP0','R503','9'),'D0N':('DSI_DATAN0','R504','8'),'D1P':('DSI_DATAP1','R505','12'),'D1N':('DSI_DATAN1','R506','11')}.items():
    E+= [('DSI '+s,[u(p4),(rr,'1'),(rr.replace('R5','R6'),'1')]),('LCD '+s,[(rr,'2'),('J501',pin)]),('SCR '+s,[(rr.replace('R5','R6'),'2'),('J601',{'CLKP':'14','CLKN':'15','D1P':'17','D1N':'18','D0P':'20','D0N':'21'}[s])])]
bad=0; used={}
for name,g in E:
    ns={pin2.get(p) for p in g}
    if len(ns)!=1 or None in ns: bad+=1; print('SPLIT',name,{p:pin2.get(p) for p in g}); continue
    n=ns.pop()
    used.setdefault(n,[]).append(name)
for n,l in used.items():
    if len(l)>1 and not (len(l)==2 and l[1].startswith('pull')): print('SHORT?',n,l); bad+=1
print('groups checked %d, wrong %d, nets %d' % (len(E), bad, len(nets)))
sys.exit(bool(bad))
