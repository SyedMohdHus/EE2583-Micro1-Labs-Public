import sys
R=0.16
def hline(x1,x2,y,hops=(),opts=""):
    hs=sorted(h for h in hops if min(x1,x2)<h<max(x1,x2))
    s=f"\\draw[{opts}] ({x1},{y})"
    for h in hs: s+=f" -- ({h-R},{y}) arc (180:0:{R})"
    return s+f" -- ({x2},{y});\n"
P={1:20,2:18.95,3:17.9,4:16.85,5:15.2,6:14.15,7:13.1,8:12.05,9:11.0,10:9.35,11:8.3,12:7.25,13:6.2,14:5.15}
VDDY=21.4; VSSY=0.3; RC4Y=1.8
X5=13.0; XG=15.5; XP=24.0; XV=9.0; XU=7.5
L=[]; a=L.append
lab=lambda x,y,t,anc="south west",sz="\\scriptsize": a(f"\\node[anchor={anc},inner sep=1.5pt,font={sz}\\sffamily] at ({x},{y}) {{{t}}};\n")
# ---------- Viva board ----------
a(r"\draw[dashed,thick] (0.4,-0.6) rectangle (9.6,22.6);"+"\n")
lab(0.6,22.6,r"\textbf{VIVA 5.4 BOARD} (controller)","south west","\\small")
# J1 + VR1
a(r"\draw (0.9,20.9) rectangle (2.5,21.9); \node[font=\tiny\sffamily,align=center] at (1.7,21.4) {J1\\DC JACK\\7--12 V};"+"\n")
a(r"\draw (3.1,20.9) rectangle (4.5,21.9); \node[font=\tiny\sffamily,align=center] at (3.8,21.4) {VR1\\5 V REG};"+"\n")
a(r"\draw (2.5,21.4) -- (3.1,21.4);"+"\n")
a(f"\\draw (4.5,{VDDY}) -- ({XV},{VDDY});\n")
lab(4.6,VDDY,r"+5 V \textit{(hot whenever J1 is powered)}","south west","\\tiny")
# U1
a(f"\\draw[thick] (4.6,1.0) rectangle ({XU},20.6);\n")
a(r"\node[font=\small\sffamily\bfseries,align=center] at (6.05,15.0) {U1};"+"\n")
a(r"\node[font=\scriptsize\sffamily,align=center,rotate=90] at (5.4,15.0) {PIC16F1829 \;(DIP-20)};"+"\n")
a(f"\\draw (6.05,{VDDY}) node[circ]{{}} -- (6.05,20.6); \\node[font=\\tiny\\sffamily,anchor=north] at (6.05,20.6) {{VDD (1)}};\n")
a(f"\\draw (6.05,1.0) -- (6.05,{VSSY}) node[circ]{{}}; \\node[font=\\tiny\\sffamily,anchor=south] at (6.05,1.0) {{VSS (20)}};\n")
a(f"\\draw (2.2,{VSSY}) -- ({XV},{VSSY}); \\draw (2.2,{VSSY}) node[ground]{{}}; \\node[font=\\scriptsize\\sffamily,anchor=east] at (2.0,-0.15) {{G1}};\n")
# header pins
pins=[ # name, dip, socket, y, wire label, target P1 pin
 ("RC5",5,"L5",P[3]),("RB6",11,"R10",P[7]),("RB4",13,"R8",P[8]),("RC0",16,"R5",P[9]),
 ("RC1",15,"R6",P[10]),("RA2",17,"R4",P[13]),("RA4",3,"L3",P[14]),("RC4",6,"L6",RC4Y)]
for n,d,s,y in pins:
    a(f"\\draw ({XU},{y}) -- (8.4,{y});\n")
    a(f"\\node[font=\\tiny\\sffamily,anchor=east] at ({XU-0.05},{y}) {{{n} ({d})}};\n")
for n,s,y in [("VDD","L1",VDDY),("VSS","R1",VSSY)]+[(p[0],p[2],p[3]) for p in pins]:
    a(f"\\draw[fill=white] (8.4,{y-0.22}) rectangle ({XV},{y+0.22}); \\node[font=\\tiny\\sffamily] at ({(8.4+XV)/2},{y}) {{{s}}};\n")
# snap
a(r"\draw (0.8,7.6) rectangle (3.4,10.8);"+"\n")
a(r"\node[font=\tiny\sffamily,align=center] at (2.1,9.2) {MPLAB SNAP\\on ICSP header\\[2pt]programming only,\\no wires to add};"+"\n")
for y,t in [(10.2,"RA0 (19) ICSPDAT"),(9.2,"RA1 (18) ICSPCLK"),(8.2,"RA3 (4) MCLR")]:
    a(f"\\draw[densely dotted] (3.4,{y}) -- (4.6,{y}); \\node[font=\\tiny\\sffamily,anchor=west] at (4.62,{y}) {{{t}}};\n")
lab(0.6,-0.75,r"L = left PIC header, R = right header (L5 = 5th socket from top). (n) = PIC pin.","north west","\\tiny")
# ---------- Hub ----------
a(r"\draw[dashed,thick] (10.6,-0.6) rectangle (24.35,22.6);"+"\n")
lab(10.8,22.6,r"\textbf{HUB BOARD} (perfboard on Viva standoffs)","south west","\\small")
a(f"\\draw[very thick] ({X5},{VDDY}) -- ({X5},3.9);\n")
a(f"\\draw[very thick] ({XG},{P[1]}) -- ({XG},{VSSY});\n")
a(f"\\node[font=\\tiny\\sffamily,rotate=90,anchor=south] at ({X5-0.05},10.2) {{+5 V RAIL (row 11)}};\n")
a(f"\\node[font=\\tiny\\sffamily,rotate=90,anchor=south] at ({XG-0.05},10.2) {{GND RAIL (row 2)}};\n")
# VDD / VSS leads
a(f"\\draw ({XV},{VDDY}) -- ({X5},{VDDY}) node[circ]{{}};\n")
a(f"\\draw ({XV},{VSSY}) -- ({XG},{VSSY}) node[circ]{{}};\n")
lab(9.75,VDDY,"W-VDD"); lab(9.75,VSSY,"W-VSS")
# cap
a(f"\\draw ({X5},16.05) node[circ]{{}} to[eC,l_={{\\tiny\\sffamily C1 470\\,\\textmu F}}] ({XG},16.05) node[circ]{{}};\n")
# P1 taps
sig={3:("RC5","servo PWM"),7:("RB6","SCL"),8:("RB4","SDA"),9:("RC0","GRN LED"),10:("RC1","RED LED"),13:("RA2","IR OUT"),14:("RA4","BUTTON")}
for p,y in P.items():
    if p==4: continue
    if p in (1,5,12):
        a(f"\\draw ({XG},{y}) node[circ]{{}} -- ({XP},{y});\n"); lab(XG+0.3,y,"GND")
    elif p in (2,6,11):
        a(f"\\draw ({X5},{y}) node[circ]{{}}"); L[-1]=""; a(hline(X5,XP,y,[XG])); a(f"\\draw ({X5},{y}) node[circ]{{}};\n"); lab(XG+0.3,y,"+5 V")
    else:
        n,f=sig[p]; a(hline(XV,XP,y,[X5,XG])); lab(9.75,y,f"W{p} {n}"); lab(XG+0.3,y,f"W{p} {f}")
# buzzer section
a(r"\draw (19.0,2.7) rectangle (21.6,4.5);"+"\n")
a(r"\node[font=\tiny\sffamily,align=center] at (20.55,3.9) {BZ1 BUZZER MODULE};"+"\n")
a(r"\node[font=\tiny\sffamily] at (19.35,3.4) {S}; \node[font=\tiny\sffamily] at (20.3,3.0) {$-$}; \node[font=\tiny\sffamily] at (21.2,3.0) {mid};"+"\n")
a(r"\draw (21.2,2.7) -- (21.2,2.45); \node[font=\tiny\sffamily,anchor=north] at (21.2,2.45) {NC};"+"\n")
a(f"\\draw ({X5},3.9) node[circ]{{}}"); L[-1]=""
a(hline(X5,19.0,3.9,[XG])); a(f"\\draw ({X5},3.9) node[circ]{{}};\n"); lab(XG+0.3,3.9,"+5 V")
a(f"\\node[npn,anchor=B] (Q) at (19.6,{RC4Y}) {{}};\n")
a(r"\node[font=\tiny\sffamily,anchor=west] at ([xshift=2pt]Q.east) {Q1 2N3904};"+"\n")
a(r"\draw (Q.C) -- (Q.C |- 0,2.7);"+"\n")
a(f"\\draw (Q.E) -- (Q.E |- 0,{VSSY}) -- ({XG},{VSSY});\n")
a(hline(XV,16.4,RC4Y,[X5,XG])); lab(9.75,RC4Y,"W15 RC4")
a(f"\\draw (16.4,{RC4Y}) to[R,l={{\\tiny\\sffamily R1 1\\,k$\\Omega$}}] (19.6,{RC4Y});\n")
# P1 connector
top=P[1]+0.5; bot=P[14]-0.5
a(f"\\draw[thick,fill=white] ({XP},{bot}) rectangle ({XP+0.7},{top});\n")
for p,y in P.items():
    a(f"\\node[font=\\tiny\\sffamily] at ({XP+0.35},{y}) {{{p}}};\n")
    if p<14: a(f"\\draw[gray] ({XP},{(y+P[p+1])/2}) -- ({XP+0.7},{(y+P[p+1])/2});\n")
a(f"\\node[font=\\scriptsize\\sffamily\\bfseries,anchor=south] at ({XP+0.35},{top}) {{P1}};\n")
a(f"\\node[font=\\tiny\\sffamily,anchor=north,align=center] at ({XP+0.35},{bot}) {{14-pin\\\\header}};\n")
# ---------- loads ----------
XL=XP+0.7
# servo
a(r"\draw[dashed,thick] (26.0,16.4) rectangle (42.2,20.9);"+"\n")
lab(26.2,20.9,r"\textbf{SERVO PLUG} (P1 pins 1--3, brown on pin 1)","south west","\\small")
a(r"\draw[thick] (36.0,16.9) rectangle (40.5,20.5); \node[font=\scriptsize\sffamily,align=center] at (38.6,18.7) {M1\\SERVO\\MG90S / SG90};"+"\n")
for p,t,c in [(1,"GND","BN"),(2,"+5 V","RD"),(3,"PWM","OG")]:
    a(f"\\draw ({XL},{P[p]}) -- (36.0,{P[p]}); \\node[font=\\tiny\\sffamily,anchor=west] at (36.05,{P[p]}) {{{t}}};\n")
    lab(26.3,P[p],f"W{p} {c}" if p==3 else c)
a(r"\node[font=\tiny\sffamily,anchor=west] at (25.2,16.85) {4 spare};"+"\n")
# board 1
a(r"\draw[dashed,thick] (26.0,10.1) rectangle (42.2,15.9);"+"\n")
lab(26.2,15.9,r"\textbf{BOARD 1: DISPLAY} (5-wire lead on P1 pins 5--9)","south west","\\small")
a(r"\draw[thick] (37.0,11.6) rectangle (40.5,15.6); \node[font=\scriptsize\sffamily,align=center] at (39.2,13.6) {U2\\OLED\\SSD1306\\128$\times$64 I$^2$C};"+"\n")
XD=27.6
for p,t in [(5,"GND"),(6,"VCC"),(7,"SCL"),(8,"SDA")]:
    hops=[XD] if p!=5 else []
    a(hline(XL,37.0,P[p],hops)); a(f"\\node[font=\\tiny\\sffamily,anchor=west] at (37.05,{P[p]}) {{{t}}};\n")
a(f"\\draw ({XD},{P[5]}) node[circ]{{}} -- ({XD},10.4) -- (34.6,10.4) -- (34.6,{P[9]});\n")
a(hline(XL,28.6,P[9],[XD]))
a(f"\\draw (28.6,{P[9]}) to[R,l={{\\tiny\\sffamily R2 330\\,$\\Omega$}}] (31.4,{P[9]}) to[leDo,l={{\\tiny\\sffamily LED1 GREEN}}] (34.6,{P[9]});\n")
for p,t in [(5,"W5 GND"),(6,"W6 +5 V"),(7,"W7 SCL"),(8,"W8 SDA")]: lab(28.0,P[p],t)
lab(XL+0.1,P[9],"W9 GRN")
# board 2
a(r"\draw[dashed,thick] (26.0,4.2) rectangle (42.2,9.75);"+"\n")
lab(26.2,4.2,r"\textbf{BOARD 2: INPUT} (5-wire lead on P1 pins 10--14)","north west","\\small")
a(r"\draw[thick] (37.5,5.7) rectangle (40.5,8.8); \node[font=\scriptsize\sffamily,align=center] at (39.3,7.25) {U3\\IR RX\\VS1838B};"+"\n")
for p,t in [(11,"VCC"),(12,"GND"),(13,"OUT")]:
    hops=[34.6] if p==11 else ([33.2] if p==13 else [])
    a(hline(XL,37.5,P[p],hops)); a(f"\\node[font=\\tiny\\sffamily,anchor=west] at (37.55,{P[p]}) {{{t}}};\n")
a(f"\\draw (28.6,{P[10]}) to[R,l_={{\\tiny\\sffamily R3 330\\,$\\Omega$}}] (31.4,{P[10]}) to[leDo,l_={{\\tiny\\sffamily LED2 RED}}] (34.6,{P[10]}) -- (34.6,{P[12]}) node[circ]{{}};\n")
a(f"\\draw ({XL},{P[10]}) -- (28.6,{P[10]});\n")
a(f"\\draw ({XL},{P[14]}) -- (29.0,{P[14]}) to[push button,l_={{\\tiny\\sffamily SW1 (lid button)}}] (33.2,{P[14]}) -- (33.2,{P[12]}) node[circ]{{}};\n")
lab(XL+0.1,P[10],"W10 RED"); lab(XL+0.1,P[11],"W11 +5 V"); lab(XL+0.1,P[12],"W12 GND"); lab(XL+0.1,P[13],"W13 IR"); lab(XL+0.1,P[14],"W14 BTN")
a(r"\node[font=\tiny\sffamily,anchor=north west,align=left] at (35.0,5.3) {RA4 uses the PIC's internal\\pull-up, so no resistor.};"+"\n")
body="".join(L)
tpl=open('template.tex').read()
open('IRLock_wiring_diagram.tex','w').write(tpl.replace('%%BODY%%',body))
