// Host adapter. Keep the same field factory, styles, icons, tabs and search as the prototype.
const host=window.chrome.webview;
document.addEventListener('pointerdown',e=>{
 if(e.button===0 && e.target.closest('.modalhead') && !e.target.closest('button'))host.postMessage('drag');
});
const hideMenu=()=>{};
let prefs={}, source={}, changed=new Set();
const names=Object.keys(sections);
const command=(id,name)=>({id,name,type:'action'});
const keys={Enter:13,Tab:9,Backspace:8,ShiftRight:161,ShiftLeft:160,ControlLeft:162,ControlRight:163,
  Space:32,ArrowUp:38,ArrowDown:40,ArrowLeft:37,ArrowRight:39,Pause:19,Home:36,End:35,Delete:46,
  Insert:45,PageUp:33,PageDown:34,Comma:188,Period:190,Slash:191,Minus:189,Equal:187,Semicolon:186,
  Quote:222,Backquote:192,BracketLeft:219,BracketRight:221,Backslash:220};
for(let i=65;i<91;i++)keys['Key'+String.fromCharCode(i)]=i;
for(let i=0;i<10;i++){keys['Digit'+i]=48+i;keys['Numpad'+i]=96+i}
for(let i=1;i<=24;i++)keys['F'+i]=111+i;
const padNames=['↑','↓','←','→','A','B','X','Y','LB','RB','Старт','Назад','Левый стик','Правый стик','LT','RT'];
const option=(id,options,initial=0)=>{
 const f=allFields.find(x=>x.id===id); f.type='select'; f.options=options; f.value=options[initial];
};
option('controller',['Клавиатура и мышь','Геймпад 1','Геймпад 2','Геймпад 3','Геймпад 4']);
option('interpolation',['Нет','Линейная','Косинусная','Кубическая'],2);
option('mic',['Шум по кнопке','Звуковой образец','Случайный шум','Микрофон устройства']);
option('magnify',['Без фильтра','HQ2x','2XSaI','Super2XSaI','SuperEagle','Строки развёртки','Билинейный','Ближайший пиксель 2×','HQ2xS','LQ2x','LQ2xS','EPX','Ближайший пиксель+ 1,5×','Ближайший пиксель 1,5×','EPX+','EPX 1,5×','EPX+ 1,5×','HQ4x','2xBRZ','3xBRZ','4xBRZ','5xBRZ']);
option('slot1',['Обычный картридж','Карта R4 / FAT','Отладочный картридж','Нет','Картридж NAND','Картридж MCROM']);
option('slot2',['Автоматически','Нет','Картридж GBA','Карта CompactFlash','Вибромодуль','Гитарный контроллер','Клавиатура пианино','Поворотный регулятор','Сканер HCV-1000','Расширение памяти','Адаптер PassME']);
option('zoom',['Автоматически','1×','1,5×','2×','2,5×','3×','4×','5×']);
option('color',['Серый','Коричневый','Красный','Розовый','Оранжевый','Жёлтый','Салатовый','Зелёный','Лесной','Мятный','Голубой','Синий','Индиго','Фиолетовый','Сиреневый','Фуксия'],10);
option('language',['Японский','Английский','Французский','Немецкий','Итальянский','Испанский'],1);
option('filter',['Чёткие пиксели','Плавное масштабирование']);
option('font',fontNames,fontNames.length-1);
option('output',['OpenGL','DirectDraw · аппаратный','DirectDraw · программный'],1);
option('render',['OpenGL 3.2','OpenGL 1.2','Программный','Отключён'],2);
option('device',['DirectSound','XAudio2','Выключен']);
option('msaa',['Выкл.','2×','4×','8×','16×','32×']);
option('sync',['Двойной звуковой процессор','Синхронный'],1);
option('capture',['Видео AVI','Звук WAV','Звук процессора DS (WAV)','Запись прохождения DSM']);
const ruNames={device:'Звуковой движок',pad10:'Старт',pad11:'Выбор',hkSwap:'Поменять содержимое экранов',
  fx4:'Смешивание полностью прозрачных пикселей',slot1:'Слот 1 · картридж DS',slot2:'Слот 2 · расширение',
  left:'Второй экран слева',loading:'Загрузка игры',hkFast:'Переключить ускорение',font:'Шрифт индикаторов',
  cpu:'Режим процессора',mic:'Источник звука',sample:'Файл микрофона',autoLua:'Запускать сценарии с игрой',
  delay:'Задержка скрытия',fullscreenStart:'Запускать эмулятор на полном экране',output:'Вывод изображения'};
for(const f of allFields)if(ruNames[f.id])f.name=ruNames[f.id];
const additions={
 display:[toggle('aspect','Сохранять пропорции',true)],
 appearance:[group('Панели Studio'),toggle('header','Верхняя панель',true),toggle('bar','Панель воспроизведения',true)],
 fullscreen:[toggle('cursor','Скрывать курсор'),toggle('windowed','Окно без рамки'),toggle('nativeMenu','Системное меню Windows')],
 controls:[group('Дополнительные назначения'),choice('mapping','Расположение кнопок',['По позиции DS','По надписям','Только вручную','Свои назначения']),
   ...['Вверх и влево','Вверх и вправо','Вниз и влево','Вниз и вправо','Отладочная кнопка'].map((name,i)=>binding('pad'+(14+i),name,0)),
   toggle('opposite','Разрешить противоположные направления'),toggle('ignoreTop','Игнорировать касания верхнего экрана'),
   toggle('ignoreOutside','Игнорировать касания за пределами экрана')],
 hotkeys:nativeHotkeys(),
 graphics:[group('Точность отрисовки'),choice('depth','Глубина цвета',['15 бит','18 бит','24 бита'],'18 бит'),
   choice('texScale','Масштаб текстур',['1×','2×','4×']),toggle('deposterize','Сглаживать цветовые переходы'),
   toggle('interpolate','Интерполяция цветов в высоком разрешении',true),toggle('lineHack','Исправлять тонкие линии',true),
   toggle('texHack','Исправлять текстуры'),toggle('depthEqual','Учитывать направление граней при равной глубине')],
 audio:[group('Обработка звука'),toggle('advancedAudio','Расширенная эмуляция звука',true)],
 firmware:[toggle('externalProfile','Использовать настройки внешней прошивки')],
 paths:[input('path9','Звуковые образцы'),input('path10','Прошивки'),group('База игр'),command('database','Импорт базы ADVANsCEne')],
 slots:[toggle('wifiCompat','Режим совместимости Wi-Fi'),slider('adapter','Номер сетевого адаптера',0,0,255,''),
   group('Карты памяти'),choice('fatType','Источник для карты R4',['Папка игры','Выбранная папка']),
   choice('cfType','Источник CompactFlash',['Выбранная папка','Файл образа','Папка игры'],'Папка игры'),
   input('cfDirectory','Папка CompactFlash'),pick('cfFile','Образ карты памяти','.img,.bin,.raw'),
   input('codeReader','Штрихкод HCV-1000')],
 tools:[group('Действия'),command('record','Начать или завершить запись'),command('playback','Воспроизвести запись'),command('script','Открыть консоль Lua')]
};
const folder=id=>/^path\d+$/.test(id)||id==='fat'||id==='cfDirectory';
const isHotkey=id=>id.startsWith('hk')||id.startsWith('key_')||id==='pad12';
const isPad=id=>/^pad(\d|1[01]|13)$/.test(id);
const originalField=field;
field=function(f){
 if(f.type==='action'){
   const blocked=!source.running&&['record','playback'].includes(f.id);
   return '<div class="row"><span>'+esc(f.name)+(blocked?'<small>Сначала откройте игру</small>':'')+'</span>'+btn('launch:'+f.id,'ArrowUpRight',f.id==='database'?'Импорт':'Открыть','',blocked?'disabled':'')+'</div>';
 }
 if(f.type==='file')return '<div class="row"><span>'+esc(f.name)+'</span><div class="control">'+btn('pick:'+f.id,'FolderOpen',(draft[f.id]||'Выбрать файл').split(/[\\/]/).pop(),'file','title="'+esc(draft[f.id])+'"')+'</div></div>';
 if(folder(f.id))return '<div class="row"><span>'+esc(f.name)+'</span><div class="control folder"><input type="text" data-pref="'+f.id+'" aria-label="'+esc(f.name)+'" maxlength="255" value="'+esc(draft[f.id])+'">'+ib('pick:'+f.id,'FolderOpen','Выбрать папку')+'</div></div>';
 if(f.id==='hkFull')return '<div class="row">Полный экран<div class="control"><kbd>F11</kbd><kbd>Esc</kbd></div></div>';
 if(f.type==='key'){
    const pad=isPad(f.id)&&gamepad();
    const waiting=listening===f.id;
    const label=pad?padNames[draft['button'+f.id.slice(3)]]||'Не задано':keyLabel(draft[f.id]);
    const hint=waiting?'Esc — отменить, Delete — убрать назначение':f.hint;
    return '<div class="row"><span>'+esc(f.name)+(hint?'<small>'+esc(hint)+'</small>':'')+'</span><div class="control">'+btn('bind:'+f.id,'',waiting?(pad?'Нажмите кнопку':'Нажмите клавишу'):label,'keycap'+(waiting?' waiting':''),'data-pref="'+f.id+'" aria-label="'+esc(f.name)+'"')+'</div></div>';
 }
 if(f.id==='nickname'||f.id==='message'||f.id==='codeReader')return originalField(f).replace('maxlength="160"','maxlength="'+({nickname:10,message:26,codeReader:16}[f.id])+'"');
 return originalField(f);
};
function gamepad(){return draft.controller!==sections.controls[2].find(f=>f.id==='controller').options[0]}
const getField=id=>allFields.find(f=>f.id===id);
const refresh=()=>{const t=$('#content').scrollTop;drawSettings();$('#content').scrollTop=t};
function put(id,v){
 draft[id]=v;
 changed.add(id);
 if(id==='theme')root.dataset.theme=v;
}
function start(data){
 source=data; changed.clear();
 for(const [section,fields] of Object.entries(additions)){
    sections[section][2].push(...fields);
    allFields.push(...fields);
 }
 for(const [section,[,,fields]] of Object.entries(sections)){
   const supported=fields.filter(f=>f.title||f.type==='action'||Object.hasOwn(data,f.id));
   sections[section][2]=supported.filter((f,i)=>!f.title || (supported[i+1]&&!supported[i+1].title));
 }
 for(const [id,v] of Object.entries(data)){
    const f=getField(id);
    prefs[id]=!f?v:f.type==='select'?(f.options[v]??f.options[0]):f.type==='toggle'?!!v:v;
 }
 const profile=getField('controller');
 profile.hint=data.connected>=0?'XInput · Геймпад '+(data.connected+1)+' подключён':'XInput · Геймпад не обнаружен';
 getField('pad12').hint='Клавиша микрофона';
 getField('left').hint='Для горизонтальной компоновки экранов';
 getField('filter').hint='Сглаживание доступно при выводе через OpenGL';
 getField('mapping').hint='В ручном режиме можно назначить клавиши и кнопки DirectInput';
 getField('background').hint='Чтобы разрешить ввод в фоне, отключите паузу при потере фокуса';
 root.dataset.theme=prefs.theme;
 settings(names[data.section]);
 $('.footnote').textContent=data.movieActive?'Настройки записи временно заменяют параметры эмулятора':'Для части изменений потребуется перезапуск эмулятора';
 $('#search').addEventListener('input',()=>host.postMessage('stopListening'));
 $('#dialog .modalhead button').blur();
 $('#content').addEventListener('input',e=>{
    const id=e.target.dataset.pref;
    if(!id)return;
    changed.add(id);
    if(id==='blurPause' && draft[id])put('background',false);
    if(id==='background' && draft[id])put('blurPause',false);
    if(id==='controller'){
      if(!gamepad())put('mapping',getField('mapping').options[2]);
      else if(draft.mapping===getField('mapping').options[2])put('mapping',getField('mapping').options[0]);
      refresh();
    }
    if(id==='mapping'){
      const m=getField(id).options.indexOf(draft.mapping);
      if(m===2)put('controller',profile.options[0]);
      else{if(!gamepad())put('controller',profile.options[1]);if(m<2)for(let i=0;i<12;i++)put('button'+i,m||i<4||i>7?i:i^1)}
      refresh();
    }
    if(id==='volume'){put('sound',draft.volume>0);const sw=$('[data-pref=sound]');if(sw)sw.checked=draft.sound}
    if(id==='width'){
      put('layout',0);
      $$('[data-choice=layout]').forEach(el=>el.setAttribute('aria-pressed',el.dataset.val==='0'));
    }
 });
 $('#content').addEventListener('click',e=>{const b=e.target.closest('[data-choice]');if(b)changed.add(b.dataset.choice)});
}
function send(action='apply'){
 const pairs=[];
 for(const id of changed){
    const f=getField(id),v=draft[id];
    let x=f?.type==='select'?f.options.indexOf(v):typeof v==='boolean'?+v:v;
    pairs.push(id+'='+String(x).replace(/[\r\n]/g,''));
 }
 host.postMessage([action,...pairs].join('\n'));
}
document.addEventListener('click',e=>{
 const action=e.target.closest('[data-do]')?.dataset.do;
 if(!action)return;
 const [cmd,id]=action.split(':');
 if(cmd!=='bind' && listening){listening='';host.postMessage('stopListening');refresh()}
 if(cmd==='tab'){category=id;listening='';$('#search').value='';drawSettings()}
 if(cmd==='close')host.postMessage('close');
 if(cmd==='apply')send();
 if(cmd==='launch'){
    if(id==='record')changed.add('capture');
    send('launch:'+id);
 }
 if(cmd==='pick')host.postMessage(action);
 if(cmd==='bind'){
    if(listening===id){listening='';host.postMessage('stopListening');refresh();return}
    listening=id;
    const port=isPad(id)&&gamepad()?getField('controller').options.indexOf(draft.controller)-1:-1;
    host.postMessage('listen:'+port);
    refresh();
 }
 if(cmd==='defaults'){
    for(const f of sections[category][2]){
      if(!f.id||['action','file','text'].includes(f.type)||f.id==='hkFull')continue;
      if(f.type==='key' && isPad(f.id)&&gamepad()){const n=+f.id.slice(3);put('button'+n,n>=4&&n<8?n^1:n===13?16:n)}
      else if(f.type==='key'){
        if(source.defaultKeys&&Object.hasOwn(source.defaultKeys,f.id))put(f.id,source.defaultKeys[f.id]);
        else if(typeof f.value==='string')put(f.id,keys[f.value]||0);
      }else put(f.id,f.value);
    }
    refresh();
 }
});
function assignNative(value){
 const id=listening;
 if(!id)return;
 if(isPad(id)&&gamepad()){
    const target='button'+id.slice(3);
    if(value!==16)for(let i=0;i<14;i++)if(i!==12&&draft['button'+i]===value)put('button'+i,draft[target]);
    put(target,value);put('mapping',getField('mapping').options[3]);
 }else{
    const other=allFields.find(f=>f.type==='key'&&f.id!==id&&draft[f.id]===value);
    if(value && other)return notify('Эта клавиша уже назначена для «'+other.name+'»','CircleAlert');
    put(id,value);
 }
 listening='';host.postMessage('stopListening');refresh();
}
document.addEventListener('keydown',e=>{
 if(!listening){if(e.code==='Escape'){e.preventDefault();host.postMessage('close')}return}
 e.preventDefault();
 if(e.code==='Escape'){listening='';host.postMessage('stopListening');refresh();return}
 const pad=isPad(listening)&&gamepad();
 if(e.code==='Delete'){assignNative(pad?16:0);return}
 if(pad||e.repeat)return;
 const hot=isHotkey(listening);
 if(hot && ['Shift','Alt','Control','Meta'].includes(e.key))return;
 if(e.code==='F11'||e.metaKey||!keys[e.code])return notify('Выберите другую клавишу','CircleAlert');
 const mods=hot?((e.altKey?1:0)|(e.ctrlKey?2:0)|(e.shiftKey?4:0)):0;
 assignNative(keys[e.code]|(mods<<16));
},true);
host.addEventListener('message',({data})=>{
 if(data.start){start(data.start);host.postMessage('loaded')}
 if(data.tab!==undefined){category=names[data.tab];listening='';$('#search').value='';drawSettings()}
 if(data.file){put(data.file,data.value);refresh()}
 if(data.button!==undefined && listening)assignNative(data.button);
});
host.postMessage('ready');
