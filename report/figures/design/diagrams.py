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

def context():
    c=begin('idef-context.pdf',468,330);frame(c,'A−0','Получение изображения театральной сцены',330)
    box(c,158,127,154,90,'Получить изображение\nтеатральной сцены',0,13,dre='A0')
    arrow(c,[(8,182),(158,182)]);text(c,78,202,'I1: Геометрия\nи параметры сцены',11)
    arrow(c,[(8,147),(158,147)]);text(c,75,155,'I2: Файл OBJ',11)
    arrow(c,[(195,285),(195,217)]);text(c,155,304,'C1: Команды\nпользователя',11)
    arrow(c,[(274,285),(274,217)]);text(c,330,304,'C2: Модели расчёта,\nкамера, размер кадра',11)
    for y,s in [(197,'O1: Изображение'),(168,'O2: Файл изображения'),(139,'O3: Сообщения')]:
        arrow(c,[(312,y),(458,y)]);text(c,385,y+8,s,10)
    arrow(c,[(197,52),(197,127)]);text(c,151,38,'M1: Пользователь',11)
    arrow(c,[(275,74),(275,127)]);text(c,335,61,'M2: Программа\nи компьютер',11)
    c.showPage();c.save()

def a0():
    c=begin('idef-a0.pdf',468,410);frame(c,'A0','Декомпозиция получения изображения',410)
    # A1..A4: staircase leaves room for inter-box labels and boundary buses.
    coords=[(61,274),(154,211),(247,148),(340,85)]
    labels=['Принять\nи проверить\nданные','Подготовить\nгеометрию\nи BVH','Рассчитать\nизображение','Показать\nи сохранить\nрезультат']
    for i,((x,y),label) in enumerate(zip(coords,labels),1):box(c,x,y,83,62,label,i,11,dre='A3' if i==3 else None)
    arrow(c,[(8,314),(61,314)]);text(c,8,329,'I1: Сцена',10,'left')
    arrow(c,[(8,288),(61,288)]);text(c,8,294,'I2: OBJ',10,'left')
    for i in range(3):
        x,y=coords[i];nx,ny=coords[i+1]
        arrow(c,[(x+83,y+18),(x+88,y+18),(x+88,ny+30),(nx,ny+30)])
    text(c,175,284,'Сцена',10)
    text(c,268,238,'Сцена\nи BVH',10)
    text(c,359,175,'Буфер\nRGB',10)
    # C2 rules and camera, shared trunk feeding every box from above.
    arrow(c,[(430,397),(430,365)],False);arrow(c,[(101,365),(430,365)],False)
    for x,y in coords:arrow(c,[(x+40,365),(x+40,y+62)])
    text(c,287,384,'C2: Правила, камера, размер кадра',10)
    # C1 command bus; commands govern input and output operations.
    arrow(c,[(37,397),(37,350),(77,350),(77,336)])
    arrow(c,[(37,350),(446,350),(446,161),(403,161),(403,147)])
    text(c,88,384,'C1: Команды',10)
    # Error output from A1 and A4 merges at right boundary.
    arrow(c,[(144,326),(149,326),(149,343),(455,343)],False)
    arrow(c,[(423,133),(455,133),(455,343)],False)
    arrow(c,[(455,343),(455,365),(464,365)]);text(c,452,375,'O3',10)
    arrow(c,[(423,112),(464,112)]);text(c,450,115,'O1',10)
    arrow(c,[(423,94),(464,94)]);text(c,450,97,'O2',10)
    # Mechanism M2 supports all computational functions; M1 is inherited
    # by A1 and A4 through separate ports. All boundary codes match A−0.
    arrow(c,[(19,55),(375,55)],False)
    for x,y in coords:arrow(c,[(x+32,55),(x+32,y)])
    text(c,93,38,'M2: Программа и компьютер',10)
    arrow(c,[(30,74),(30,249),(77,249),(77,274)])
    arrow(c,[(30,74),(389,74),(389,85)])
    text(c,320,38,'M1: Пользователь',10)
    text(c,9,83,'M1',9)
    c.showPage();c.save()

def a3():
    c=begin('idef-a3.pdf',468,345);frame(c,'A3','Декомпозиция расчёта изображения',345)
    coords=[(69,211),(200,145),(331,79)]
    labels=['Сформировать\nлучи пикселей','Найти пересечения\nи освещение\nслоёв','Смешать слои\nи записать\nпиксели']
    for i,((x,y),s) in enumerate(zip(coords,labels),1):box(c,x,y,100,64,s,i,11)
    arrow(c,[(9,177),(200,177)]);text(c,9,194,'I1: Сцена',10,'left')
    # Prepared scene forks into resolution (A31), geometry/lights (A32),
    # and background (A33); no new external input is introduced.
    arrow(c,[(35,177),(35,62),(317,62),(317,111),(331,111)])
    text(c,219,66,'Фон',10)
    arrow(c,[(169,228),(184,228),(184,195),(200,195)])
    text(c,189,240,'Лучи',10)
    arrow(c,[(300,163),(315,163),(315,130),(331,130)])
    text(c,343,190,'Цвета и α\nслоёв',10)
    arrow(c,[(431,111),(462,111)]);text(c,450,124,'O1',10)
    arrow(c,[(445,333),(445,304)],False);arrow(c,[(119,304),(445,304)],False)
    for x,y in coords:arrow(c,[(x+50,304),(x+50,y+64)])
    text(c,265,322,'C1 (= C2): правила, камера, размер кадра',10)
    arrow(c,[(9,43),(396,43)],False)
    for x,y in coords:arrow(c,[(x+65,43),(x+65,y)])
    text(c,8,30,'M1 (= M2 родителя): программа и компьютер',10,'left')
    c.showPage();c.save()

def flowbox(c,x,y,w,h,s,kind='process'):
    if kind=='decision':
        p=c.beginPath();p.moveTo(x+w/2,y+h);p.lineTo(x+w,y+h/2);p.lineTo(x+w/2,y);p.lineTo(x,y+h/2);p.close();c.drawPath(p)
    elif kind=='terminal':c.roundRect(x,y,w,h,14)
    else:c.rect(x,y,w,h)
    text(c,x+w/2,y+h/2+len(s.split('\n'))*6-10,s,12)

def pixel():
    c=begin('pixel-flow.pdf',468,650)
    flowbox(c,149,606,170,32,'Луч пикселя','terminal')
    flowbox(c,125,548,218,40,'C = 0; τ = 1; tmin = 0')
    flowbox(c,125,483,218,44,'Ближайшее пересечение\nв (tmin, +∞) через BVH')
    flowbox(c,159,401,150,58,'Есть попадание?','decision')
    flowbox(c,147,322,174,58,'α > 0?','decision')
    flowbox(c,99,239,270,56,'Рассчитать локальное освещение\nC ← C + τ α Csurf; τ ← τ (1 − α)')
    flowbox(c,159,155,150,58,'τ = 0?','decision')
    flowbox(c,25,87,255,40,'tmin ← следующее число после t')
    flowbox(c,311,87,139,40,'C ← C + τ Cbg')
    flowbox(c,165,18,150,32,'Вернуть C','terminal')
    arrow(c,[(234,606),(234,588)]);arrow(c,[(234,548),(234,527)])
    arrow(c,[(234,483),(234,459)]);arrow(c,[(234,401),(234,380)])
    text(c,246,389,'Да',11)
    arrow(c,[(309,430),(412,430),(412,127)]);text(c,350,437,'Нет',11)
    arrow(c,[(234,322),(234,295)]);text(c,247,308,'Да',11)
    arrow(c,[(147,351),(18,351),(18,107),(25,107)]);text(c,87,358,'Нет',11)
    arrow(c,[(234,239),(234,213)])
    arrow(c,[(159,184),(125,184),(125,127)]);text(c,136,193,'Нет',11)
    arrow(c,[(309,184),(460,184),(460,60),(290,60),(290,50)]);text(c,335,192,'Да',11)
    arrow(c,[(153,87),(153,73),(8,73),(8,505),(125,505)])
    arrow(c,[(380,87),(380,34),(315,34)])
    c.showPage();c.save()

def frame_flow():
    c=begin('frame-flow.pdf',468,580)
    flowbox(c,152,536,164,30,'Снимок сцены','terminal')
    flowbox(c,149,448,170,58,'Геометрия\nизменилась?','decision')
    flowbox(c,30,360,220,50,'Преобразовать сетки;\nпостроить BVH')
    flowbox(c,116,289,270,44,'Сформировать луч\nочередного пикселя')
    flowbox(c,116,217,270,45,'Вычислить цвет пикселя\nи записать в линейный буфер')
    flowbox(c,167,125,168,64,'Все пиксели\nобработаны?','decision')
    flowbox(c,109,56,284,44,'Преобразовать в sRGB;\nпередать кадр с номером состояния')
    flowbox(c,177,8,148,30,'Готовый кадр','terminal')
    arrow(c,[(234,536),(234,506)])
    arrow(c,[(149,477),(100,477),(100,410)]);text(c,111,488,'Да',11)
    arrow(c,[(319,477),(421,477),(421,346),(251,346),(251,333)]);text(c,353,488,'Нет',11)
    arrow(c,[(140,360),(140,346),(251,346)],False)
    arrow(c,[(251,289),(251,262)]);arrow(c,[(251,217),(251,189)])
    arrow(c,[(167,157),(16,157),(16,311),(116,311)]);text(c,126,168,'Нет',11)
    arrow(c,[(251,125),(251,100)]);text(c,264,113,'Да',11)
    arrow(c,[(251,56),(251,38)])
    c.showPage();c.save()

context();a0();a3();pixel();frame_flow()
if HERE != OUT:shutil.copyfile(__file__,OUT/'diagrams.py')
print('Generated five vector diagrams and saved editable generator.')
