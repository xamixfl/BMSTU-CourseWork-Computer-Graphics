"""Vector diagrams for the course report. Coordinates are in PDF points.
Run with Python and ReportLab installed; Times New Roman must be available.
"""
from pathlib import Path
import sys,math,shutil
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

def begin(name,w=468,h=340):
    c=canvas.Canvas(str(OUT/name),pagesize=(w,h))
    c.setTitle(name.replace('.pdf',''))
    c.setLineWidth(.7)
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
    p=c.beginPath();p.moveTo(*points[0])
    for q in points[1:]:p.lineTo(*q)
    c.drawPath(p)
    if head:
        (x0,y0),(x1,y1)=points[-2:];a=math.atan2(y1-y0,x1-x0)
        p=c.beginPath();p.moveTo(x1,y1)
        for d in [-.45,.45]:p.lineTo(x1-5*math.cos(a+d),y1-5*math.sin(a+d))
        p.close();c.drawPath(p,fill=1)

def box(c,x,y,w,h,label,number=None,size=12,dre=None):
    c.rect(x,y,w,h)
    lines=label.split('\n');yy=y+h/2+(len(lines)-1)*(size+2)/2-3
    text(c,x+w/2,yy,label,size)
    if number is not None:text(c,x+w-7,y+5,str(number),10,align='right')
    if dre:text(c,x+w,y-12,dre,9,align='right')

def frame(c,node,title,h=340):
    c.rect(1,1,466,h-2)
    c.line(1,22,467,22)
    text(c,9,8,node,10,'left',True)
    text(c,235,8,title,10)

# IDEF0 and algorithm drawing helpers.
def c_text(c,x,y,s,size=16,align='center',bold=False):
    c.setFont('TNR-B' if bold else 'TNR',size)
    for i,line in enumerate(s.split('\n')):
        yy=y-i*(size+3)
        if align=='left':c.drawString(x,yy,line)
        elif align=='right':c.drawRightString(x,yy,line)
        else:c.drawCentredString(x,yy,line)

def c_box(c,x,y,w,h,label,node,size=18,dre=None):
    c.rect(x,y,w,h)
    lines=label.split('\n')
    c_text(c,x+w/2,y+h/2+(len(lines)-1)*(size+3)/2+4,label,size)
    c_text(c,x+w-8,y+7,node,min(16,size),'right')
    if dre:c_text(c,x+w,y-28,dre,13,'right')

def c_frame(c,w,h,node):
    c.rect(1,1,w-2,h-2);c.line(1,29,w-1,29)
    c_text(c,10,9,node,15,'left',True)

def context():
    c=begin('idef-context.pdf',468,375);c_frame(c,468,375,'A−0')
    c_box(c,153,125,162,85,'Получить изображение\nтеатральной сцены','A0',12,dre='A0')
    for points in [[(8,183),(153,183)],[(8,146),(153,146)]]:arrow(c,points)
    c_text(c,76,204,'I1: Геометрия\nи параметры сцены',11)
    c_text(c,74,155,'I2: Файл OBJ',11)
    labels=[(8,'C1: Команды\nпользователя'),
            (122,'C2: Правила\nпроверки\nи обработки\nданных'),
            (236,'C3: Правила\nподготовки геометрии\nи построения BVH'),
            (352,'C4: Модели расчёта\nизображения,\nкамера и размер\nкадра')]
    for x,s in labels:c_text(c,x,354,s,10,'left')
    for points in [[(55,298),(55,235),(174,235),(174,210)],
                   [(168,298),(168,245),(214,245),(214,210)],
                   [(283,298),(283,255),(255,255),(255,210)],
                   [(398,298),(398,265),(296,265),(296,210)]]:arrow(c,points)
    arrow(c,[(315,182),(458,182)]);c_text(c,385,195,'O1: Изображение',11)
    arrow(c,[(315,148),(458,148)]);c_text(c,385,162,'O2: Сообщения',11)
    arrow(c,[(235,63),(235,125)])
    c_text(c,235,44,'M1: Программные модули',11)
    c.showPage();c.save()

def a0():
    c=begin('idef-a0.pdf',780,700);c_frame(c,780,700,'A0')
    coords=[(75,420),(235,325),(395,230),(555,115)]
    names=['Принять\nи проверить\nданные','Подготовить\nгеометрию\nи BVH','Рассчитать\nизображение','Показать\nи сохранить\nрезультат']
    for i,((x,y),s) in enumerate(zip(coords,names),1):
        c_box(c,x,y,115,80,s,f'A{i}',18,dre='A3' if i==3 else None)
    arrow(c,[(8,460),(75,460)]);c_text(c,8,476,'I1: Сцена',15,'left')
    arrow(c,[(8,435),(75,435)]);c_text(c,8,419,'I2: OBJ',15,'left')
    # Commands and three independent controls are routed to their functions.
    headers=[(10,'C1: Команды\nпользователя'),
             (195,'C2: Правила\nпроверки\nи обработки данных'),
             (390,'C3: Правила\nподготовки геометрии\nи построения BVH'),
             (590,'C4: Модели расчёта\nизображения,\nкамера и размер кадра')]
    for x,s in headers:c_text(c,x,665,s,16,'left')
    for points in [[(100,585),(100,500)],
                   [(265,585),(265,555),(165,555),(165,500)],
                   [(470,585),(470,570),(292,570),(292,405)],
                   [(670,585),(670,550),(452,550),(452,310)]]:arrow(c,points)
    # Scene data and BVH are distinct interfaces, not a single merged arrow.
    arrow(c,[(190,452),(214,452),(214,365),(235,365)])
    c_text(c,263,439,'Данные\nо сцене',16)
    arrow(c,[(350,379),(370,379),(370,280),(395,280)])
    c_text(c,420,366,'Данные\nо сцене',16)
    arrow(c,[(350,349),(382,349),(382,250),(395,250)])
    c_text(c,392,318,'BVH',16,'left')
    arrow(c,[(510,258),(530,258),(530,175),(555,175)])
    c_text(c,584,278,'Изображение',16)
    # A1 interprets export commands. A4 receives derived output settings,
    # never a second direct C1 connection.
    arrow(c,[(190,435),(207,435),(207,218),(654,218),(654,195)])
    c_text(c,215,300,'Параметры\nвывода',15,'left')
    # Merge diagnostic messages into one output; image is one output too.
    arrow(c,[(190,483),(220,483),(220,535),(685,535)],False)
    arrow(c,[(670,147),(685,147),(685,535)],False)
    arrow(c,[(685,535),(773,535)])
    c_text(c,774,563,'O2:\nСообщения',14,'right')
    arrow(c,[(670,176),(680,176),(680,110),(773,110)])
    c_text(c,774,143,'O1:\nИзображение',14,'right')
    # M1 is decomposed into concrete software modules on its branches.
    arrow(c,[(20,70),(612,70)],False)
    for (x,y) in coords:arrow(c,[(x+57,70),(x+57,y)])
    c_text(c,8,290,'Модуль\nредактирования\nи проверки\nданных',16,'left')
    c_text(c,305,200,'Модуль\nобработки\nгеометрии',16,'left')
    c_text(c,465,100,'Модуль\nвизуализации',16,'left')
    c_text(c,625,93,'Модуль вывода\nизображения',16,'left')
    c_text(c,40,43,'M1: Программные модули',17,'left')
    c.showPage();c.save()

def bridge_arrow(c,points,crossings=(),head=True):
    """Right-angle arrow with explicit bridges at unrelated crossings."""
    radius=5
    for (x0,y0),(x1,y1) in zip(points,points[1:]):
        if y0==y1 and x1>x0:
            positions=sorted(x for x,y in crossings if y==y0 and x0<x<x1)
            p=c.beginPath();p.moveTo(x0,y0)
            for x in positions:
                p.lineTo(x-radius,y0)
                p.curveTo(x-radius,y0+radius*1.4,x+radius,y0+radius*1.4,x+radius,y0)
            p.lineTo(x1,y1);c.drawPath(p)
        else:arrow(c,[(x0,y0),(x1,y1)],False)
    if head:
        x0,y0=points[-2];x1,y1=points[-1]
        arrow(c,[(x1-(x1-x0)*.01,y1-(y1-y0)*.01),(x1,y1)])


def a3():
    c=begin('idef-a3.pdf',780,620);c_frame(c,780,620,'A3')
    c_box(c,100,355,160,90,'Сформировать\nлучи пикселей','A31',18)
    c_box(c,330,275,175,110,'Определить\nпересечения\nи рассчитать\nосвещение','A32',17)
    c_box(c,580,155,170,100,'Рассчитать\nитоговые цвета\nпикселей','A33',17)
    # One inherited mechanism serves all three functions. Crossings with
    # data arrows are bridged below and are not branch points.
    arrow(c,[(20,75),(665,75)],False)
    for x,y in [(180,355),(417,275),(665,155)]:arrow(c,[(x,75),(x,y)])
    c_text(c,20,43,'M1: Модуль визуализации',16,'left')
    bridge_arrow(c,[(280,320),(280,125),(560,125),(560,185),(580,185)],[(417,125)])
    c_text(c,490,140,'Фон',15)
    bridge_arrow(c,[(8,320),(330,320)],[(180,320)])
    c_text(c,8,339,'I1: Данные о сцене',15,'left')
    bridge_arrow(c,[(8,292),(330,292)],[(180,292),(280,292)])
    c_text(c,8,270,'I2: BVH',15,'left')
    # A31 supplies rays to A32 only; there is no A31--A33 data arrow.
    arrow(c,[(260,400),(300,400),(300,360),(330,360)])
    c_text(c,280,430,'Лучи\nпикселей',14,'left')
    arrow(c,[(505,325),(545,325),(545,225),(580,225)])
    c_text(c,553,350,'Цвета и\nнепрозрачности\nслоёв',14,'left')
    arrow(c,[(750,200),(766,200),(766,270),(774,270)])
    c_text(c,774,299,'O1:\nИзображение',14,'right')
    c_text(c,390,591,'C1: Модели расчёта изображения,\nкамера и размер кадра',17)
    arrow(c,[(735,540),(735,515),(180,515)],False)
    for x,y in [(180,445),(417,385),(665,255)]:arrow(c,[(x,515),(x,y)])
    c_text(c,166,477,'Камера\nи кадр',15,'right')
    c_text(c,432,464,'Освещение\nи тени',15,'left')
    c_text(c,680,418,'Смешивание\nцветов',14,'left')
    c.showPage();c.save()


def flowbox(c,x,y,w,h,s,kind='process'):
    if kind=='decision':
        p=c.beginPath();p.moveTo(x+w/2,y+h);p.lineTo(x+w,y+h/2);p.lineTo(x+w/2,y);p.lineTo(x,y+h/2);p.close();c.drawPath(p)
    elif kind=='terminal':c.roundRect(x,y,w,h,14)
    else:c.rect(x,y,w,h)
    text(c,x+w/2,y+h/2+len(s.split('\n'))*6-10,s,12)

FLOW_WIDTH=340

def algorithm_box(c,cx,y,w,h,label,kind='process',size=15):
    """Flowchart symbol. Coordinates describe the actual top/bottom edges."""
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
    paragraph.drawOn(c,x+12,y+(h-height)/2+2)
    # Fail early if a label cannot fit its symbol (not counting indentation).
    available=w-(24 if kind in ('predefined','data') else 12)
    assert all(pdfmetrics.stringWidth(re.sub('<[^>]+>','',s),'TNR',size)<=available for s in lines),(label,w)


def pixel():
    c=begin('pixel-flow.pdf',550,790);cx=275
    algorithm_box(c,cx,748,FLOW_WIDTH,28,'Начало',kind='terminal')
    algorithm_box(c,cx,680,FLOW_WIDTH,43,'C ← 0; τ ← 1; t<sub>min</sub> ← 0')
    algorithm_box(c,cx,625,FLOW_WIDTH,32,'A',kind='loop-start')
    algorithm_box(c,cx,548,FLOW_WIDTH,54,'Найти ближайшее пересечение\nв (t<sub>min</sub>, +∞) через BVH',kind='predefined')
    algorithm_box(c,cx,460,FLOW_WIDTH,60,'Пересечение\nнайдено?',kind='decision')
    algorithm_box(c,cx,378,FLOW_WIDTH,54,'Рассчитать локальный цвет C<sub>h</sub>\nс учётом прожекторов и теней',kind='predefined')
    algorithm_box(c,cx,305,FLOW_WIDTH,48,'C ← C + τ α<sub>h</sub> C<sub>h</sub>\nτ ← τ (1 − α<sub>h</sub>)')
    algorithm_box(c,cx,235,FLOW_WIDTH,42,'t<sub>min</sub> ← следующее число после t')
    algorithm_box(c,cx,140,FLOW_WIDTH,65,'A: завершить при τ = 0\nили отсутствии пересечения',kind='loop-end')
    algorithm_box(c,cx,75,FLOW_WIDTH,40,'C ← C + τ C<sub>bg</sub>')
    algorithm_box(c,cx,12,FLOW_WIDTH,30,'Вернуть C',kind='terminal')
    for y0,y1 in [(748,723),(680,657),(625,602),(548,520),(460,432),(378,353),(305,277),(235,205),(140,115),(75,42)]:
        arrow(c,[(cx,y0),(cx,y1)])
    c_text(c,cx+13,442,'Да',13,'left')
    # The no-hit branch joins the vertical flow above the closing boundary;
    # it does not enter the side of a process or of the loop symbol.
    arrow(c,[(cx+FLOW_WIDTH/2,490),(500,490),(500,218),(cx,218)],False)
    c_text(c,472,502,'Нет',13)
    c.showPage();c.save()


def frame_flow():
    c=begin('frame-flow.pdf',550,790);cx=275
    algorithm_box(c,cx,748,FLOW_WIDTH,28,'Начало',kind='terminal')
    algorithm_box(c,cx,680,FLOW_WIDTH,42,'Данные сцены, камера\nи размер кадра W × H',kind='data')
    algorithm_box(c,cx,577,FLOW_WIDTH,72,'Нужна подготовка\nгеометрии и BVH?',kind='decision')
    algorithm_box(c,cx,500,FLOW_WIDTH,50,'Преобразовать сетки\nи построить BVH',kind='predefined')
    algorithm_box(c,cx,419,FLOW_WIDTH,55,'B: k от 0 до WH − 1',kind='loop-start')
    algorithm_box(c,cx,337,FLOW_WIDTH,56,'u ← k mod W; v ← k div W\nСформировать луч пикселя (u, v)')
    algorithm_box(c,cx,255,FLOW_WIDTH,54,'Вычислить линейный\nцвет пикселя',kind='predefined')
    algorithm_box(c,cx,190,FLOW_WIDTH,40,'Записать цвет в пиксель (u, v)')
    algorithm_box(c,cx,126,FLOW_WIDTH,34,'B',kind='loop-end')
    algorithm_box(c,cx,62,FLOW_WIDTH,40,'Преобразовать линейные цвета\nв экранное изображение')
    algorithm_box(c,cx,10,FLOW_WIDTH,28,'Вернуть изображение',kind='terminal')
    for y0,y1 in [(748,722),(680,649),(577,550),(500,474),(419,393),(337,309),(255,230),(190,160),(126,102),(62,38)]:
        arrow(c,[(cx,y0),(cx,y1)])
    c_text(c,cx+13,561,'Да',13,'left')
    arrow(c,[(cx+FLOW_WIDTH/2,613),(500,613),(500,486),(cx,486)],False)
    c_text(c,472,625,'Нет',13)
    c.showPage();c.save()


if '--flows-only' in sys.argv:
    pixel();frame_flow()
elif '--revised-only' in sys.argv:
    a3();pixel();frame_flow()
else:
    context();a0();a3()
    if '--idef-only' not in sys.argv:pixel();frame_flow()
if HERE != OUT:shutil.copyfile(__file__,OUT/'diagrams.py')
print('Generated requested vector diagrams.')
