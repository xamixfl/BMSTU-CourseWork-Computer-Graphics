"""Vector diagrams for the course report. Coordinates are in PDF points.
Run with Python and ReportLab installed; Times New Roman and Arial must be available.
"""
from pathlib import Path
import sys,math,shutil,json
from PIL import Image
try:
    from reportlab.pdfgen import canvas
except ImportError:
    sys.path.append(r'C:\Users\Алексей\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\Lib\site-packages')
    from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

HERE=Path(__file__).parent
OUT=HERE if HERE.name=='design' else HERE/'preview'/'figures'/'design'
OUT.mkdir(parents=True,exist_ok=True)
pdfmetrics.registerFont(TTFont('TNR',r'C:\Windows\Fonts\times.ttf'))
pdfmetrics.registerFont(TTFont('TNR-B',r'C:\Windows\Fonts\timesbd.ttf'))

from reportlab.lib.pagesizes import A4, landscape
pdfmetrics.registerFont(TTFont('Arial',r'C:\Windows\Fonts\arial.ttf'))
pdfmetrics.registerFont(TTFont('Arial-B',r'C:\Windows\Fonts\arialbd.ttf'))
DRAWINGS = {}
CURRENT = None

def begin(name, w=550, h=790):
    global CURRENT
    CURRENT = name
    DRAWINGS[name] = {'boxes': [], 'arrows': [], 'labels': []}
    c = canvas.Canvas(str(OUT / name), pagesize=A4 if name.endswith('-flow.pdf') else landscape(A4))
    c.setTitle(name.replace('.pdf', ''))
    c.setAuthor('А. Понарин')
    c.setLineWidth(.7)
    if name.endswith('-flow.pdf'):
        scale = min((A4[0]-24)/w, (A4[1]-24)/h, 1.0)
        c.translate((A4[0]-w*scale)/2, (A4[1]-h*scale)/2)
        c.scale(scale, scale)
    return c

def text(c,x,y,s,size=11,align='center',bold=False):
    lines=s.split('\n');c.setFont('TNR-B' if bold else 'TNR',size)
    for i,line in enumerate(lines):
        # White backing keeps labels readable; routes are designed to avoid them.
        width=pdfmetrics.stringWidth(line,'TNR-B' if bold else 'TNR',size)
        left=x-width/2 if align=='center' else x if align=='left' else x-width
        c.setFillColorRGB(1,1,1);c.rect(left-1,y-i*(size+2)-2,width+2,size+3,fill=1,stroke=0)
        c.setFillColorRGB(0,0,0)
        c.drawString(left,y-i*(size+2),line)


def arrow(c,points,head=True):
    DRAWINGS[CURRENT]['arrows'].append({'points': points, 'head': head})
    p=c.beginPath();p.moveTo(*points[0])
    if CURRENT.endswith('-flow.pdf'):
        for q in points[1:]:p.lineTo(*q)
        c.drawPath(p)
    else:
        # Ramus-like rounded elbows. A fine white separation distinguishes
        # crossing lines from joined branches; junctions are marked separately.
        for i in range(1,len(points)-1):
            a,b,d=points[i-1],points[i],points[i+1]
            l1=math.dist(a,b);l2=math.dist(b,d)
            r=min(7,l1/2,l2/2)
            u=((b[0]-a[0])/l1,(b[1]-a[1])/l1)
            v=((d[0]-b[0])/l2,(d[1]-b[1])/l2)
            q=(b[0]-u[0]*r,b[1]-u[1]*r)
            z=(b[0]+v[0]*r,b[1]+v[1]*r)
            p.lineTo(*q)
            k=.55228475
            p.curveTo(q[0]+u[0]*r*k,q[1]+u[1]*r*k,
                z[0]-v[0]*r*k,z[1]-v[1]*r*k,*z)
        p.lineTo(*points[-1])
        c.saveState();c.setStrokeColorRGB(1,1,1);c.setLineWidth(3.2)
        c.drawPath(p);c.setStrokeColorRGB(0,0,0);c.setLineWidth(1)
        c.drawPath(p);c.restoreState()
    if head:
        (x0,y0),(x1,y1)=points[-2:];a=math.atan2(y1-y0,x1-x0)
        size=5 if CURRENT.endswith('-flow.pdf') else 7
        p=c.beginPath();p.moveTo(x1,y1)
        for d in [-.42,.42]:p.lineTo(x1-size*math.cos(a+d),y1-size*math.sin(a+d))
        p.close();c.drawPath(p,fill=1)

def c_text(c,x,y,s,size=16,align='center',bold=False):
    font=('TNR-B' if bold else 'TNR') if CURRENT.endswith('-flow.pdf') else ('Arial-B' if bold else 'Arial')
    c.setFont(font,size)
    for i,line in enumerate(s.split('\n')):
        yy=y-i*(size+3)
        width=pdfmetrics.stringWidth(line,font,size)
        left=x-width/2 if align=='center' else x if align=='left' else x-width
        DRAWINGS[CURRENT]['labels'].append({'text':line,'x':left,'y':yy,'w':width,'size':size})
        c.drawString(left,yy,line)

def junction(c,x,y):
    DRAWINGS[CURRENT].setdefault('junctions',[]).append((x,y))
    c.circle(x,y,2,stroke=0,fill=1)

def code(c,x,y,label,align='left'):
    c_text(c,x,y,label,11,align)

def leader(c,points):
    DRAWINGS[CURRENT].setdefault('leaders',[]).append(points)
    c.saveState();c.setLineWidth(.55)
    p=c.beginPath();p.moveTo(*points[0])
    for q in points[1:]:p.lineTo(*q)
    c.drawPath(p);c.restoreState()

def c_box(c,x,y,w,h,label,node,size=17,child=None):
    c.setLineWidth(1);c.rect(x,y,w,h)
    lines=label.split('\n')
    assert all(pdfmetrics.stringWidth(s,'Arial-B',size)<=w-18 for s in lines),label
    c_text(c,x+w/2,y+h/2+(len(lines)-1)*(size+3)/2-5,label,size,bold=True)
    c_text(c,x+8,y+h-17,node,11,'left')
    c_text(c,x+w-8,y+7,node[-1],12,'right')
    if child:c_text(c,x+w,y-18,child,11,'right')
    DRAWINGS[CURRENT]['boxes'].append({'x':x,'y':y,'w':w,'h':h,'node':node,'label':label})

def master(c,node,title,page):
    w,h=landscape(A4)
    left,right,bottom,top=12,w-12,12,h-12
    hb,ft=top-52,bottom+26
    x1,x2,x3=left+116,left+406,left+706
    c.setLineWidth(.55)
    c.rect(left,bottom,right-left,top-bottom)
    c.line(left,hb,right,hb);c.line(left,ft,right,ft)
    for x in [x1,x2,x3]:c.line(x,hb,x,top)
    c_text(c,left+4,top-10,'ИСПОЛЬЗУЕТСЯ В:',6.5,'left')
    c_text(c,x1+4,top-11,'АВТОР: А. Понарин',7,'left')
    c_text(c,x1+4,top-26,'ПРОЕКТ: Театральная сцена',7,'left')
    c_text(c,x1+4,top-44,'ЗАМЕЧАНИЯ:  1  2  3  4  5  6  7  8  9  10',6.5,'left')
    c_text(c,x1+195,top-11,'ДАТА: 07.12.2026',6.5,'left')
    c_text(c,x1+195,top-26,'ПЕРЕСМОТР: 8',6.5,'left')
    for x in [x2+13,x2+135,x2+235]:c.line(x,hb,x,top)
    c_text(c,x2+140,top-10,'ЧИТАТЕЛЬ',6.5,'left')
    c_text(c,x2+240,top-10,'ДАТА',6.5,'left')
    for i,s in enumerate(['РАЗРАБАТЫВАЕТСЯ','ЧЕРНОВИК','РЕКОМЕНДОВАНО','ПУБЛИКАЦИЯ']):
        yy=top-i*13
        if i:c.line(x2,yy,x2+135,yy)
        c_text(c,x2+17,yy-9,s,6.5,'left')
        if i==0:c.rect(x2+2,yy-11,9,9,fill=1)
    c_text(c,x3+4,top-10,'КОНТЕКСТ:',6.5,'left')
    if node=='A-0':c_text(c,(x3+right)/2,top-33,'ВЕРХ',7)
    else:
        count=1 if node=='A0' else 3
        for i in range(count):
            xx,yy=x3+17+i*23,top-25-i*4
            fill=count==1 or i==(0 if node=='A1' else 2)
            c.rect(xx,yy-10,20,10,fill=int(fill))
        c_text(c,x3+5,hb+4,'A-0' if node=='A0' else 'A0',6.5,'left')
    for x in [left+96,right-134,right-50]:c.line(x,bottom,x,ft)
    c_text(c,left+5,bottom+9,'УЗЕЛ: '+node,8,'left')
    c_text(c,left+102,bottom+9,'НАЗВАНИЕ: '+title,7.2,'left')
    c_text(c,right-129,bottom+9,'№ AP2612077'+str(page),7,'left')
    c_text(c,right-45,bottom+9,'ЛИСТ: '+str(page),7,'left')
    c.saveState();c.translate(left,ft)
    scale=(right-left)/1200;c.scale(scale,scale);c.setLineWidth(1)

def finish(c):
    for x,y in set(map(tuple,DRAWINGS[CURRENT].get('junctions',[]))):
        c.circle(x,y,2,stroke=0,fill=1)
    c.restoreState();c.showPage();c.save()


def context():
    c=begin('idef-context.pdf')
    master(c,'A-0','Моделировать оформление театральной сцены',1)
    c_box(c,410,280,380,200,'Моделировать\nоформление\nтеатральной сцены','A0',22,child='A0')
    c_text(c,240,675,'Алгоритмы построения\nи преобразования моделей',16)
    c_text(c,600,675,'Модель Фонга\nи смешивание слоёв',16)
    c_text(c,1000,675,'Алгоритмы\nвизуализации',16)
    for p in [[(240,610),(240,550),(470,550),(470,480)],
              [(600,610),(600,480)],
              [(1000,610),(1000,550),(730,550),(730,480)]]:arrow(c,p)
    for y,t in [(440,'Встроенные\nмодели'),(390,'Параметры\nпредметов'),
                (340,'Параметры\nпрожекторов'),(290,'Параметры камеры\nи размер кадра')]:
        arrow(c,[(15,y),(410,y)]);c_text(c,205,y+33,t,16)
    arrow(c,[(790,410),(1185,410)]);c_text(c,990,430,'Изображение сцены',16)
    arrow(c,[(790,320),(1185,320)]);c_text(c,990,340,'Сообщения об ошибках',16)
    arrow(c,[(600,100),(600,280)]);c_text(c,620,165,'Программные\nмодули',16,'left')
    c_text(c,25,48,'Точка зрения: разработчик программы.',13,'left')
    c_text(c,25,23,'Цель: определить формирование сцены и построение её изображения.',13,'left')
    finish(c)

def a0():
    c=begin('idef-a0.pdf')
    master(c,'A0','Моделировать оформление театральной сцены',2)
    c_box(c,180,420,240,135,'Получить\nгеометрию сцены','A1',17,child='A1')
    c_box(c,510,285,240,135,'Вычислить данные\nкамеры, материалов\nи прожекторов','A2',17)
    c_box(c,840,150,240,135,'Построить и вывести\nизображение сцены','A3',17,child='A3')
    c_text(c,280,700,'Алгоритмы построения\nи преобразования моделей',16)
    c_text(c,630,700,'Модель Фонга\nи смешивание слоёв',16)
    c_text(c,950,700,'Алгоритмы\nвизуализации',16)
    arrow(c,[(300,635),(300,555)]);code(c,310,637,'C1')
    arrow(c,[(700,635),(700,600),(1000,600)],False);code(c,710,637,'C2')
    arrow(c,[(700,600),(700,420)]);junction(c,700,600)
    arrow(c,[(1000,600),(1000,285)])
    arrow(c,[(1100,635),(1100,580),(730,580)],False);code(c,1110,637,'C3')
    arrow(c,[(730,580),(730,420)])
    arrow(c,[(730,580),(1070,580),(1070,285)]);junction(c,730,580);junction(c,1070,580)
    for y,k,t in [(505,'I1','Встроенные\nмодели'),(455,'I2','Параметры\nпредметов')]:
        arrow(c,[(15,y),(180,y)]);code(c,18,y+5,k);c_text(c,25,y+33,t,14.5,'left')
    arrow(c,[(15,330),(510,330)]);code(c,18,314,'I3')
    c_text(c,25,370,'Параметры\nпрожекторов',14.5,'left')
    arrow(c,[(15,305),(510,305)]);code(c,18,289,'I4')
    c_text(c,25,270,'Параметры камеры\nи размер кадра',14.5,'left')
    arrow(c,[(420,465),(465,465),(465,360),(510,360)])
    c_text(c,480,505,'Данные о гранях\nпредметов сцены\nи параметры материалов',14,'left')
    leader(c,[(465,465),(475,475),(475,480),(478,480)])
    arrow(c,[(750,330),(795,330),(795,215),(840,215)])
    c_text(c,805,380,'Данные сцены',14.5,'left')
    leader(c,[(795,330),(805,340),(805,350),(810,355)])
    arrow(c,[(420,520),(445,520),(445,665),(1195,665)])
    arrow(c,[(750,390),(780,390),(780,665)],False);junction(c,780,665)
    arrow(c,[(1080,250),(1150,250),(1150,665)],False);junction(c,1150,665)
    c_text(c,1185,705,'Сообщения\nоб ошибках',14.5,'right');code(c,1170,649,'O2')
    arrow(c,[(1080,205),(1195,205)]);code(c,1170,213,'O1')
    c_text(c,1188,180,'Изображение\nсцены',14.5,'right')
    # One common riser for the two mechanisms of A1 halves input crossings.
    arrow(c,[(760,15),(760,80)],False);code(c,770,20,'M1')
    arrow(c,[(290,80),(1040,80)],False);junction(c,760,80)
    arrow(c,[(290,80),(290,390)],False)
    arrow(c,[(290,390),(240,390),(240,420)])
    arrow(c,[(290,390),(340,390),(340,420)]);junction(c,290,390)
    arrow(c,[(630,80),(630,285)]);junction(c,630,80)
    arrow(c,[(930,80),(930,150)]);junction(c,930,80)
    arrow(c,[(1040,80),(1040,150)])
    c_text(c,35,410,'Модуль обработки\nкоманд',14.5,'left')
    leader(c,[(240,405),(220,405),(215,400),(185,400)])
    c_text(c,355,382,'Модуль\nобработки\nгеометрии',14,'left')
    leader(c,[(340,405),(345,405),(350,400),(350,397)])
    c_text(c,445,195,'Модуль\nвизуализации',14.5,'left')
    leader(c,[(630,185),(610,185),(605,180),(575,180)])
    c_text(c,915,115,'Модуль\nвизуализации',14,'right')
    c_text(c,1055,115,'Модуль вывода\nизображения',14,'left')
    c_text(c,500,45,'Программные модули',14.5,'left')
    leader(c,[(760,50),(725,50),(720,45),(690,45)])
    finish(c)

def a1():
    c=begin('idef-a1.pdf')
    master(c,'A1','Получить геометрию сцены',3)
    c_box(c,180,420,240,135,'Получить данные\nпредметов сцены','A11',17)
    c_box(c,510,285,240,135,'Вычислить координаты\nвершин в сцене','A12',17)
    c_box(c,840,150,240,135,'Сформировать\nтреугольники и\nвычислить их нормали','A13',17)
    c_text(c,610,700,'Алгоритмы построения\nи преобразования моделей',16)
    arrow(c,[(630,635),(630,600),(300,600)],False);code(c,640,637,'C1')
    arrow(c,[(630,600),(960,600)],False);junction(c,630,600)
    for x,y in [(300,555),(630,420),(960,285)]:
        arrow(c,[(x,600),(x,y)]);junction(c,x,600)
    for y,k,t in [(505,'I1','Встроенные\nмодели'),(455,'I2','Параметры\nпредметов')]:
        arrow(c,[(15,y),(180,y)]);code(c,18,y+5,k);c_text(c,25,y+33,t,14.5,'left')
    arrow(c,[(420,465),(465,465),(465,360),(510,360)])
    c_text(c,480,505,'Данные предметов\nсцены',14.5,'left')
    leader(c,[(465,465),(475,475),(475,490),(478,490)])
    arrow(c,[(750,330),(795,330),(795,215),(840,215)])
    c_text(c,805,370,'Координаты вершин\nпредметов сцены',14.5,'left')
    leader(c,[(795,330),(805,340),(805,345)])
    arrow(c,[(420,520),(445,520),(445,650),(1195,650)])
    arrow(c,[(750,390),(780,390),(780,650)],False);junction(c,780,650)
    arrow(c,[(1080,250),(1150,250),(1150,650)],False);junction(c,1150,650)
    c_text(c,1185,700,'Сообщения\nоб ошибках',14.5,'right');code(c,1170,634,'O1')
    arrow(c,[(1080,205),(1195,205)]);code(c,1170,213,'O2')
    c_text(c,1185,110,'Данные о гранях\nпредметов сцены\nи параметры материалов',14,'right')
    leader(c,[(1170,205),(1170,145),(1165,135),(1165,125)])
    arrow(c,[(300,15),(300,420)]);code(c,310,20,'M1')
    c_text(c,35,390,'Модуль обработки\nкоманд',14.5,'left')
    leader(c,[(300,375),(270,375),(265,380),(185,380)])
    arrow(c,[(760,15),(760,80)],False);code(c,770,20,'M2')
    arrow(c,[(630,80),(960,80)],False);junction(c,760,80)
    for x,y in [(630,285),(960,150)]:
        arrow(c,[(x,80),(x,y)]);junction(c,x,80)
    c_text(c,760,115,'Модуль обработки\nгеометрии',14.5)
    finish(c)

def a3():
    c=begin('idef-a3.pdf')
    master(c,'A3','Построить и вывести изображение сцены',4)
    coords=[(100,440),(370,340),(640,240),(910,140)]
    names=['Получить\nлучи наблюдения','Найти и упорядочить\nпересечения',
           'Рассчитать освещение\nи смешать слои','Сформировать,\nпоказать и сохранить\nизображение']
    for i,((x,y),t) in enumerate(zip(coords,names),1):c_box(c,x,y,220,130,t,'A3'+str(i),17)
    c_text(c,620,700,'Модель Фонга\nи смешивание слоёв',16)
    c_text(c,950,700,'Алгоритмы\nвизуализации',16)
    arrow(c,[(760,650),(760,370)]);code(c,770,635,'C1')
    arrow(c,[(1090,650),(1090,620),(230,620)],False);code(c,1100,635,'C2')
    for x,y in [(230,570),(540,470),(830,370),(1090,270)]:
        arrow(c,[(x,620),(x,y)]);junction(c,x,620)
    arrow(c,[(15,370),(80,370)],False);code(c,18,377,'I1')
    arrow(c,[(80,370),(80,505),(100,505)])
    arrow(c,[(80,370),(340,370),(340,385),(370,385)]);junction(c,80,370)
    arrow(c,[(80,370),(80,275),(610,275),(610,285),(640,285)])
    c_text(c,15,620,'Параметры\nкамеры и\nразмер кадра',14,'left')
    leader(c,[(80,505),(80,555),(85,565),(85,575)])
    c_text(c,95,350,'Данные о гранях\nпредметов сцены\nи параметры материалов',13.5,'left')
    c_text(c,425,225,'Параметры прожекторов,\nматериалов и фона',14.5,'left')
    leader(c,[(570,275),(570,255),(560,245),(560,240)])
    arrow(c,[(320,505),(345,505),(345,430),(370,430)])
    c_text(c,350,545,'Данные о лучах\nнаблюдения',14.5,'left')
    leader(c,[(345,505),(350,510),(350,518)])
    arrow(c,[(590,410),(615,410),(615,325),(640,325)])
    c_text(c,625,450,'Упорядоченные\nпересечения',14.5,'left')
    leader(c,[(615,410),(620,415),(620,420),(625,422)])
    arrow(c,[(860,305),(885,305),(885,205),(910,205)])
    c_text(c,895,350,'Цвета пикселей\nв RGB',14.5,'left')
    leader(c,[(885,305),(890,315),(890,325),(895,325)])
    arrow(c,[(1130,245),(1170,245),(1170,665),(1195,665)])
    c_text(c,1185,700,'Сообщения\nоб ошибках',14.5,'right');code(c,1175,649,'O1')
    arrow(c,[(1130,195),(1195,195)]);code(c,1170,203,'O2')
    c_text(c,1185,115,'Изображение\nсцены',14.5,'right')
    leader(c,[(1185,195),(1185,145),(1175,130),(1175,127)])
    arrow(c,[(720,15),(720,80)],False);code(c,730,20,'M1')
    arrow(c,[(400,80),(980,80)],False);junction(c,720,80)
    # A31 and A32 share the lower part of their visualization-module branch.
    arrow(c,[(400,80),(400,310)],False)
    arrow(c,[(400,310),(280,310),(280,440)])
    arrow(c,[(400,310),(480,310),(480,340)]);junction(c,400,310)
    arrow(c,[(750,80),(750,240)]);junction(c,750,80)
    arrow(c,[(980,80),(980,140)])
    arrow(c,[(1070,15),(1070,140)]);code(c,1080,20,'M2')
    c_text(c,110,420,'Модуль\nвизуализации',14.5,'left')
    leader(c,[(280,410),(260,410),(255,405),(235,405)])
    c_text(c,770,225,'Модуль\nвизуализации',14.5,'left')
    c_text(c,700,45,'Модуль визуализации',14,'right')
    leader(c,[(720,50),(710,50),(705,45),(703,45)])
    c_text(c,1055,45,'Модуль вывода изображения',14,'right')
    leader(c,[(1070,50),(1065,50),(1060,45),(1058,45)])
    finish(c)

def flowbox(c,x,y,w,h,s,kind='process'):
    if kind=='decision':
        p=c.beginPath();p.moveTo(x+w/2,y+h);p.lineTo(x+w,y+h/2);p.lineTo(x+w/2,y);p.lineTo(x,y+h/2);p.close();c.drawPath(p)
    elif kind=='terminal':c.roundRect(x,y,w,h,14)
    else:c.rect(x,y,w,h)
    text(c,x+w/2,y+h/2+len(s.split('\n'))*6-10,s,12)

FLOW_WIDTH=340

def algorithm_box(c,cx,y,w,h,label,kind='process',size=15):
    """Flowchart symbol. Coordinates describe the actual top/bottom edges."""
    DRAWINGS[CURRENT]['boxes'].append({'x':cx-w/2,'y':y,'w':w,'h':h,'label':label,'kind':kind})
    x=cx-w/2;p=c.beginPath()
    if kind=='decision':
        p.moveTo(cx,y+h);p.lineTo(x+w,y+h/2);p.lineTo(cx,y);p.lineTo(x,y+h/2);p.close();c.drawPath(p)
    elif kind in ('loop-start','loop-end'):
        cut=min(18,h*.42)
        vertices=([(x,y),(x+w,y),(x+w,y+h-cut),(x+w-cut,y+h),(x+cut,y+h),(x,y+h-cut)]
                  if kind=='loop-start' else
                  [(x,y+cut),(x+cut,y),(x+w-cut,y),(x+w,y+cut),(x+w,y+h),(x,y+h)])
        p.moveTo(*vertices[0])
        for point in vertices[1:]:p.lineTo(*point)
        p.close();c.drawPath(p)
    elif kind=='terminal':c.roundRect(x,y,w,h,h/2)
    elif kind=='data':
        d=15;p.moveTo(x,y);p.lineTo(x+w-d,y);p.lineTo(x+w,y+h);p.lineTo(x+d,y+h);p.close();c.drawPath(p)
    else:
        c.rect(x,y,w,h)
        if kind=='predefined':
            c.line(x+10,y,x+10,y+h);c.line(x+w-10,y,x+w-10,y+h)
    from reportlab.platypus import Paragraph
    from reportlab.lib.styles import ParagraphStyle
    import re
    lines=label.split('\n');leading=size+3
    paragraph=Paragraph('<br/>'.join(lines),ParagraphStyle(
        'symbol',fontName='TNR',fontSize=size,leading=leading,
        alignment=1,spaceBefore=0,spaceAfter=0))
    _,height=paragraph.wrap(w-24,h)
    assert height <= h-4, (label, height, h)
    paragraph.drawOn(c,x+12,y+(h-height)/2+2)
    # Fail early if a label cannot fit its symbol (not counting indentation).
    available=w-(24 if kind in ('predefined','data') else 12)
    assert all(pdfmetrics.stringWidth(re.sub('<[^>]+>','',s),'TNR',size)<=available for s in lines),(label,w)


def flow_column(c, items, height, gap=22):
    positions={};top=height-20
    for key,label,kind,h in items:
        y=top-h
        algorithm_box(c,275,y,FLOW_WIDTH,h,label,kind=kind)
        positions[key]={'bottom':y,'top':top,'middle':y+h/2}
        top=y-gap
    return positions

def link(c, positions, first, second):
    arrow(c,[(275,positions[first]['bottom']),(275,positions[second]['top'])])

def pixel():
    c=begin('pixel-flow.pdf',550,940)
    items=[
        ('start','Начало','terminal',28),
        ('input','Луч наблюдения, данные о гранях\nпредметов сцены и параметры материалов','data',44),
        ('hits','Собрать пересечения полным\nперебором с учётом ближайшей\nнепрозрачной поверхности','predefined',64),
        ('sort','Упорядочить пересечения\nпо расстоянию','process',46),
        ('init','C ← 0; τ ← 1; n ← число пересечений','process',38),
        ('loop','A: i от 0 до n − 1,\nпока τ > 0','loop-start',52),
        ('duplicate','Эта точка пересечения\nуже учтена?','decision',76),
        ('shade','Рассчитать цвет C<sub>h</sub> по Фонгу\nс учётом прожекторов и теней','predefined',54),
        ('blend','C ← C + τ α<sub>h</sub> C<sub>h</sub>\nτ ← τ (1 − α<sub>h</sub>)','process',50),
        ('endloop','A','loop-end',34),
        ('background','C ← C + τ C<sub>bg</sub>','process',42),
        ('return','Вернуть C','terminal',30),
    ]
    p=flow_column(c,items,940)
    for first,second in [('start','input'),('input','hits'),('hits','sort'),('sort','init'),
                         ('init','loop'),('loop','duplicate'),('duplicate','shade'),
                         ('shade','blend'),('blend','endloop'),('endloop','background'),('background','return')]:
        link(c,p,first,second)
    c_text(c,289,p['shade']['top']+8,'Нет',13,'left')
    merge=p['endloop']['top']+11
    arrow(c,[(445,p['duplicate']['middle']),(500,p['duplicate']['middle']),
             (500,merge),(275,merge)],False)
    c_text(c,472,p['duplicate']['middle']+13,'Да',13)
    c.showPage();c.save()

def frame_flow():
    # This diagram describes frame_render, not the GUI message loop.
    c=begin('frame-flow.pdf',550,912)
    items=[
        ('start','Начало','terminal',28),
        ('input','Данные о гранях предметов сцены, запрос\nна создание кадра и текущий номер запроса','data',46),
        ('allocate','Проверить размеры и\nсоздать кадр с буфером','predefined',48),
        ('created','Кадр и буфер\nуспешно созданы?','decision',72),
        ('prepare','Вычислить данные камеры,\nматериалов и прожекторов','predefined',48),
        ('workers','Запустить рабочие потоки;\nтекущим потоком также\nвыполнить расчёт строк изображения','predefined',64),
        ('wait','Дождаться завершения\nсозданных рабочих потоков','process',48),
        ('failed','Ошибка выделения памяти\nили запрос устарел?','decision',72),
        ('success','Записать время и предупреждения;\nрезультат ← кадр','process',48),
        ('cleanup','Освободить созданный кадр;\nрезультат ← NULL','process',48),
        ('return','Вернуть результат','terminal',30),
    ]
    p=flow_column(c,items,912)
    for first,second in [('start','input'),('input','allocate'),('allocate','created'),
                         ('created','prepare'),('prepare','workers'),('workers','wait'),
                         ('wait','failed'),('failed','success'),('cleanup','return')]:link(c,p,first,second)
    c_text(c,289,p['prepare']['top']+8,'Да',13,'left')
    c_text(c,289,p['success']['top']+8,'Нет',13,'left')
    # Failure routes converge before cleanup; success bypasses cleanup.
    failure=p['cleanup']['top']+7
    arrow(c,[(445,p['created']['middle']),(500,p['created']['middle']),
             (500,failure),(275,failure)],False)
    arrow(c,[(445,p['failed']['middle']),(500,p['failed']['middle'])],False)
    c_text(c,472,p['created']['middle']+13,'Нет',13)
    c_text(c,472,p['failed']['middle']+13,'Да',13)
    arrow(c,[(275,failure),(275,p['cleanup']['top'])])
    success_join=(p['cleanup']['bottom']+p['return']['top'])/2
    arrow(c,[(275,p['success']['bottom']),(275,p['success']['bottom']-7),
             (80,p['success']['bottom']-7),(80,success_join),(275,success_join)],False)
    c.showPage();c.save()

if '--flows-only' in sys.argv:
    pixel();frame_flow()
else:
    context();a0();a1();a3()
    if '--all' in sys.argv or not (OUT/'pixel-flow.pdf').exists():pixel()
    if '--all' in sys.argv or '--refresh-frame' in sys.argv or not (OUT/'frame-flow.pdf').exists():frame_flow()
if '--audit' in sys.argv:
    (OUT/'diagram-geometry.json').write_text(json.dumps(DRAWINGS,ensure_ascii=False,indent=2),encoding='utf-8')
print('Generated the requested diagram set.')
