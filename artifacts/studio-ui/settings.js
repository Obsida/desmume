'use strict';

// Each section supplies its own controls, defaults and search terms.
const group = title=>({title});
const toggle = (id,name,value=false,hint)=>({id,name,value,hint,type:'toggle'});
const choice = (id,name,options,value=options[0],hint)=>({id,name,value,options,hint,type:'select'});
const slider = (id,name,value,min,max,unit='',step=1)=>({id,name,value,min,max,unit,step,type:'range'});
const input = (id,name,value='',type='text')=>({id,name,value,type});
const binding = (id,name,value)=>input(id,name,value,'key');
const pick = (id,name,accept)=>({id,name,type:'file',accept,value:''});
const themeNames=studioThemes.map(theme=>theme.name);
const sections={
  display:['Monitor','Экраны',[
    group('Расположение'),input('layout','Компоновка',0,'layout'),
    toggle('left','Второй экран слева',false,'В вертикальной раскладке второй экран окажется сверху.'),
    toggle('swap','Поменять содержимое дисплеев'),
    toggle('session','Второй экран по центру в Studio',false,'Над ним появится таймер, а быстрые слоты займут один ряд.'),
    toggle('labels','Подписи дисплеев'),
    slider('width','Ширина второй колонки в Studio',33,28,38,'%'),
    slider('gap','Промежуток',22,0,50,' пкс',2),
    group('Изображение'),choice('rotation','Поворот',[0,90,180,270]),
    choice('filter','Фильтр',['Чёткие пиксели','Плавное масштабирование','Строки развёртки']),
    toggle('bezels','Скруглённые рамки',true)
  ]],
  appearance:['Palette','Оформление',[
    group('Цветовая тема'),{...input('theme','Тема интерфейса',0,'theme'),options:themeNames},
    group('Оболочка Studio'),toggle('timer','Время игры',true),toggle('statusbar','Строка состояния',true),
    group('Индикаторы поверх игры'),toggle('fps','Частота кадров'),toggle('frames','Счётчик кадров'),
    toggle('inputHud','Нажатия кнопок'),toggle('lag','Пропуски кадров'),toggle('rtcHud','Часы консоли'),toggle('micHud','Микрофон'),
    choice('font','Шрифт индикаторов',['Моноширинный','Системный','Пиксельный'])
  ]],
  fullscreen:['Maximize','Полный экран',[
    group('Панель воспроизведения'),toggle('autoHide','Скрывать автоматически',true,'Двигайте указатель, чтобы вернуть панель.'),
    slider('delay','Задержка скрытия',3,1,10,' с'),toggle('black','Чёрный фон'),
    group('Окно приложения'),toggle('fullscreenStart','Начинать игру на полном экране'),choice('monitor','Монитор',['Основной','Второй']),
    toggle('top','Поверх других окон'),toggle('lock','Зафиксировать размер окна'),toggle('integer','Целочисленный масштаб'),
    choice('zoom','Размер окна',['1×','1,5×','2×','2,5×','3×','4×','5×'],'2×')
  ]],
  graphics:['Box','Графика и 3D',[
    group('Вывод изображения'),choice('output','Видеовыход',['OpenGL','DirectDraw · аппаратный','DirectDraw · программный']),
    choice('render','Рендерер 3D',['OpenGL 3.2','OpenGL 1.2','Программный','Отключён']),
    choice('res','Внутреннее разрешение',['1× · 256 × 192','2× · 512 × 384','3× · 768 × 576','4× · 1024 × 768']),
    choice('magnify','Фильтр увеличения',['Без фильтра','LQ2x','LQ2xS','HQ2x','HQ4x','HQ2xS','2XSaI','Super2XSaI','SuperEagle','Строки развёртки','Билинейный','Ближайший пиксель 2×','Ближайший пиксель 1,5×','Ближайший пиксель+ 1,5×','EPX','EPX+','EPX 1.5X','EPX+ 1.5X','2xBRZ','3xBRZ','4xBRZ','5xBRZ']),
    choice('msaa','Сглаживание MSAA',['Выкл.','2×','4×','8×']),toggle('vsync','Вертикальная синхронизация',true),
    group('Эффекты'),...['Текстуры','Обводка полигонов','Туман','Тени','Полупрозрачность','Сглаживание текстур','Точность глубины'].map((n,i)=>toggle('fx'+i,n,i<5)),
    slider('threads','Потоки рендерера',4,1,16)
  ]],
  audio:['Volume2','Звук и микрофон',[
    group('Вывод'),toggle('sound','Звук',true),slider('volume','Громкость',75,0,100,'%'),
    choice('device','Устройство',['По умолчанию','Динамики','Наушники']),choice('interpolation','Интерполяция',['Нет','Линейная','Косинусная']),
    choice('sync','Синхронизация',['Двойной звуковой процессор','Синхронный']),choice('method','Метод синхронизации',['N','Z','P']),
    slider('buffer','Размер буфера',100,20,300,' мс',10),
    group('Микрофон DS'),choice('mic','Источник микрофона',['Шум по кнопке','Встроенный сэмпл','WAV-файл','Микрофон устройства']),
    pick('sample','Аудиосэмпл','.wav')
  ]],
  controls:['Gamepad2','Управление',[
    group('Устройства ввода'),choice('controller','Профиль',['Клавиатура и мышь','Геймпад 1','Геймпад 2']),
    toggle('stylus','Курсор стилуса',true),toggle('background','Фоновый ввод'),slider('deadzone','Мёртвая зона стика',15,0,50,'%'),
    group('Кнопки Nintendo DS'),...Object.entries({Вверх:'ArrowUp',Вниз:'ArrowDown',Влево:'ArrowLeft',Вправо:'ArrowRight',A:'KeyX',B:'KeyZ',X:'KeyS',Y:'KeyA',L:'KeyQ',R:'KeyW',Старт:'Enter',Выбор:'ShiftRight',Микрофон:'KeyM','Закрыть крышку':'KeyL'}).map(([name,value],i)=>binding('pad'+i,name,value))
  ]],
  hotkeys:['Keyboard','Горячие клавиши',[
    group('Сессия'),binding('hkPause','Пауза и продолжение','Space'),binding('hkFrame','Следующий кадр','KeyN'),
    binding('hkFast','Переключить ускорение','KeyF'),binding('hkFull','Полный экран','F11'),binding('hkSwap','Сменить сторону экрана','KeyT'),
    group('Состояния и снимки'),binding('hkSave','Сохранить в активный слот','F5'),binding('hkLoad','Загрузить активный слот','F7'),binding('hkShot','Снимок экранов','F9')
  ]],
  core:['Cpu','Эмуляция',[
    group('Процессор'),choice('cpu','Режим процессора',['Интерпретатор','Динамическая рекомпиляция (JIT)']),
    slider('block','Размер блока JIT',12,1,100),toggle('timing','Точные тайминги шины',true),toggle('hacks','Исправления для отдельных игр'),
    group('Скорость'),toggle('limit','Ограничение частоты кадров',true),choice('skip','Пропуск кадров',['Авто','Выкл.','1','2','3','4','5','6','7','8','9']),
    toggle('blurPause','Пауза при потере фокуса'),choice('loading','Загрузка игры',['Целиком в память','Чтение с диска']),
    group('Совместимость'),toggle('swi','Обрабатывать SWI через BIOS'),toggle('patch','Исправление задержки DelayLoop SWI'),toggle('debug','Режим отладки 8 МБ'),toggle('ensata','Режим Ensata')
  ]],
  firmware:['CircuitBoard','BIOS и прошивка',[
    group('Внешние образы'),toggle('bios','Использовать внешний BIOS'),pick('arm9','BIOS ARM9','.bin'),pick('arm7','BIOS ARM7','.bin'),
    toggle('firm','Внешняя прошивка'),pick('firmImage','Файл прошивки','.bin'),toggle('boot','Запуск через прошивку'),
    group('Профиль консоли'),input('nickname','Имя игрока','Игрок'),input('message','Приветствие','Windvale'),
    choice('language','Язык',['Японский','Английский','Французский','Немецкий','Итальянский','Испанский'],'Английский'),input('color','Любимый цвет','#7de3bc','color'),
    choice('month','Месяц рождения',Array.from({length:12},(_,i)=>i+1)),choice('day','День рождения',Array.from({length:31},(_,i)=>i+1))
  ]],
  paths:['Folder','Сохранения и пути',[
    group('Данные игры'),choice('detect','Определение типа памяти',['Встроенное','По базе данных']),
    choice('memory','Тип памяти',['Автоматически','EEPROM','FRAM','FLASH']),toggle('backup','Создавать резервные копии',true),
    toggle('lastFolder','Запоминать последнюю папку',true),choice('format','Формат снимков',['PNG','BMP']),
    group('Папки'),...['Игры','Сохранения','Импорт и экспорт','Состояния','Быстрые слоты','Снимки','Видео','Читы','Lua'].map((n,i)=>input('path'+i,n,'./'+['roms','battery','backup','states','slots','screenshots','movies','cheats','lua'][i])),
    pick('db','База ADVANsCEne','.xml,.dat')
  ]],
  slots:['HardDrive','Слоты и связь',[
    group('Картриджи'),choice('slot1','Слот 1 · картридж DS',['Обычный картридж','Карта R4 / FAT','Отладочный картридж','Нет']),choice('slot2','Слот 2 · расширение',['Нет','Картридж GBA','Карта CompactFlash','Вибромодуль','Гитарный контроллер','Клавиатура пианино','Поворотный регулятор','Сканер HCV-1000','Расширение памяти']),
    pick('gba','Картридж GBA','.gba'),input('fat','Папка FAT','./fat'),choice('rtc','Часы RTC',['Системное время','Фиксированное время']),input('date','Дата и время','2026-03-15T12:00','datetime-local'),
    group('Беспроводная связь'),toggle('wifi','Wi-Fi'),choice('network','Сетевой адаптер',['Системный','Ethernet']),input('mac','MAC-адрес','00:09:BF:12:34:56')
  ]],
  tools:['Video','Запись и Lua',[
    group('Запись прохождения'),choice('movie','Старт записи',['С начала игры','С текущего кадра']),input('author','Автор','Игрок'),toggle('readonly','Только чтение',true),
    choice('capture','Захват',['AVI','WAV','WAV (SPU)','DSM']),pick('replay','Воспроизвести запись','.dsm'),
    group('Сценарии'),pick('lua','Файл Lua','.lua'),toggle('autoLua','Запускать вместе с игрой'),toggle('console','Показывать консоль')
  ]]
};
const allFields=Object.values(sections).flatMap(s=>s[2]).filter(f=>f.id);
const defaults=Object.fromEntries(allFields.map(f=>[f.id,f.value]));
let draft={}, category='display', listening='';

function field(f) {
  if(f.title)return `<h3 class="group">${f.title}</h3>`;
  const {id,name,type}=f, v=draft[id], a=`data-pref="${id}" aria-label="${esc(name)}"`;
  const options=(labels,cls,art)=>`<div role="group" aria-label="${name}" class="choices ${cls}">${labels.map((n,i)=>
    `<button data-choice="${id}" data-val="${i}" aria-pressed="${v===i}">${art(i)}<span>${n}</span></button>`).join('')}</div>`;
  switch(type) {
    case 'layout':return options(layouts.map(x=>x[1]),'layouts',i=>`<div class="scheme s${i}"><i></i><i></i></div>`);
    case 'theme':return options(themeNames,'themes',i=>`<div class="theme-window" data-theme="${i}" aria-hidden="true">
      <div class="theme-top"></div><div class="theme-stage"><i></i><i></i></div><div class="theme-bar"></div>
    </div>${icon('Check')}`);
  }
  let control;
  if(type==='select')control=`<select ${a}>${f.options.map(x=>`<option value="${esc(x)}" ${x===v?'selected':''}>${esc(x)}${id==='rotation'?'°':''}</option>`).join('')}</select>`;
  else if(type==='toggle')control=`<input ${a} class="switch" type="checkbox" role="switch" ${v?'checked':''}>`;
  else if(type==='range')control=`<input ${a} type="range" min="${f.min}" max="${f.max}" step="${f.step}" value="${v}"><output>${v}${f.unit}</output>`;
  else if(type==='file')control=`<label class="btn file">${icon('FolderOpen')}<span>${esc(v||'Выбрать файл')}</span><input ${a} type="file" accept="${f.accept}"></label>`;
  else if(type==='key')control=btn('bind:'+id,'',listening===id?'Нажмите клавишу':keyName(v),'keycap',a);
  else control=`<input ${a} type="${type}" value="${esc(v)}" maxlength="160">`;
  return `<div class="row"><div>${esc(name)}${f.hint?`<small>${esc(f.hint)}</small>`:''}</div><div class="control">${control}</div></div>`;
}
function drawSettings() {
  const term=$('#search').value.toLowerCase().trim();
  $$('#tabs button').forEach(b=>b.setAttribute('aria-pressed',!term&&b.dataset.do==='tab:'+category));
  const html=term?Object.values(sections).map(([,name,fields])=>{
    const found=fields.filter(f=>f.id&&[name,f.name,f.hint,...(f.options||[])].join(' ').toLowerCase().includes(term));
    return found.length?`<h3 class="group">${name}</h3>`+found.map(field).join(''):'';
  }).join(''):sections[category][2].map(field).join('');
  $('#content').innerHTML=`<h2>${term?'Результаты поиска':sections[category][1]}</h2>`+(html||'<p class="zero">Нет совпадений. Попробуйте другое слово.</p>');
  $('#content').scrollTop=0;
  $$('#content input[type=range]').forEach(range);
}
function settings(id='display') {
  category=Object.hasOwn(sections,id)?id:'display';
  draft={...prefs};listening='';
  modal('Настройки','Settings',`<div class="settings">
    <div class="rail"><label class="search">${icon('Search')}<input type="search" id="search" placeholder="Поиск настроек" aria-label="Поиск настроек"></label>
    <div id="tabs">${Object.entries(sections).map(([id,[i,n]])=>btn('tab:'+id,i,n,'plain')).join('')}</div></div>
    <div id="content"></div></div>`,
    btn('defaults','RotateCcw','Сбросить','plain')+'<span class="footnote">Настройки ядра показаны для примера</span><div class="grow"></div>'+btn('close','','Отмена')+btn('apply','','Применить','primary'),'wide');
  drawSettings();
  $('#search').oninput=()=>{listening='';drawSettings()};
  $('#content').oninput=e=>{
    const el=e.target,id=el.dataset.pref;
    if(!id)return;
    const f=allFields.find(f=>f.id===id);
    if(el.type==='file'){
      if(el.files[0])el.previousElementSibling.textContent=draft[id]=el.files[0].name;
    }else draft[id]=el.type==='checkbox'?el.checked:typeof f.value==='number'?Number(el.value):el.value;
    if(f.type==='range'){range(el);el.nextElementSibling.value=draft[id]+f.unit}
  };
  $('#content').onclick=e=>{
    const b=e.target.closest('[data-choice]');
    if(!b)return;
    draft[b.dataset.choice]=+b.dataset.val;
    $$('button',b.parentNode).forEach(el=>el.setAttribute('aria-pressed',el===b));
    if(b.dataset.choice==='theme')root.dataset.theme=draft.theme;
  };
}
function listenTo(id){
  if(listening) $(`[data-pref="${listening}"]`).textContent=keyName(draft[listening]);
  listening=id;
  $(`[data-pref="${id}"]`).textContent='Нажмите клавишу';
}
function assignKey(code) {
  if(code!=='Escape'){
    const conflict=allFields.find(f=>f.type==='key'&&f.id!==listening&&draft[f.id]===code);
    if(conflict)return notify('Клавиша уже назначена для «'+conflict.name+'»','CircleAlert');
    draft[listening]=code;
  }
  $(`[data-pref="${listening}"]`).textContent=keyName(draft[listening]);
  listening='';
}
