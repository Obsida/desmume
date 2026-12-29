// Command codes are stable identifiers in the emulator's INI file.
const nativeKeyGroups=[
 ['Игра и эмуляция',{
  OpenROM:'Открыть игру',ReloadROM:'Загрузить игру заново',Reset:'Перезапустить игру',
  CpuMode:'Переключить режим процессора',JitBlockSizeDec:'Уменьшить блок JIT',JitBlockSizeInc:'Увеличить блок JIT',
  FastForward:'Ускорение при удержании',IncreaseSpeed:'Увеличить скорость',DecreaseSpeed:'Уменьшить скорость',
  FrameLimitToggle:'Ограничение частоты кадров',AutoHold:'Удерживать нажатые кнопки',AutoHoldClear:'Отпустить все кнопки',
  ToggleRasterizer:'Сменить режим отрисовки',LCDsLayoutMode:'Сменить компоновку экранов',
  Rotate0:'Обычная ориентация',Rotate90:'Поворот на 90°',Rotate180:'Поворот на 180°',Rotate270:'Поворот на 270°'
 }],
 ['Громкость, микрофон и стилус',{
  IncreaseVolume:'Громче',DecreaseVolume:'Тише',Mic_Prev_Sample:'Предыдущий звук микрофона',
  Mic_Next_Sample:'Следующий звук микрофона',Toggle_Cursor:'Показать или скрыть курсор',
  StylusAutoHold:'Удерживать стилус',IncreasePressure:'Усилить нажатие стилуса',DecreasePressure:'Ослабить нажатие стилуса'
 }],
 ['Индикаторы и запись',{
  QuickScreenshot:'Снимок без выбора файла',ToggleFrameDisplay:'Счётчик кадров',ToggleFPSDisplay:'Частота кадров',
  ToggleInputDisplay:'Отображение нажатий',ToggleLagDisplay:'Счётчик задержек',ResetLagCounter:'Сбросить счётчик задержек',
  ToggleReadOnly:'Режим «Только чтение»',PlayMovie:'Воспроизвести запись',RecordMovie:'Записать прохождение',
  StopMovie:'Остановить запись или воспроизведение',RecordWAV:'Запись звука в WAV',RecordAVI:'Запись видео в AVI'
 }],
 ['Слоты сохранений',{
  NextSaveSlot:'Следующий слот',PreviousSaveSlot:'Предыдущий слот',
  ...Object.fromEntries(['SaveToSlot','LoadFromSlot','SelectSlot'].flatMap((action,i)=>
   Array.from({length:10},(_,n)=>[action+(n+1)%10,['Сохранить в слот','Загрузить из слота','Выбрать слот'][i]+' '+(n+1)])))
 }],
 ['Турборежим кнопок',Object.fromEntries(Object.entries({Up:'Вверх',Down:'Вниз',Left:'Влево',Right:'Вправо',A:'A',B:'B',X:'X',Y:'Y',L:'L',R:'R',Select:'Выбор',Start:'Старт'}).map(([id,name])=>['Turbo'+id,'Турбо · '+name]))],
 ['Слои изображения',Object.fromEntries(['Main','Sub'].flatMap((screen,i)=>{
  const which=i?'Второй экран':'Основной экран';
  return [['Toggle_'+screen+'_GPU',which+' · все слои'],['Toggle_'+screen+'_OBJ_Layer',which+' · объекты'],
    ...[0,1,2,3].map(n=>['Toggle_'+screen+'_BG_'+n+'_Layer',which+' · фон '+n])];
 }))],
 ['Инструменты',{
  ListCheats:'Список читов',SearchCheats:'Поиск читов',ToggleCheats:'Включить или отключить читы',
  NewLuaScript:'Открыть сценарий Lua',CloseLuaScripts:'Закрыть сценарии Lua',MostRecentLuaScript:'Последний сценарий Lua'
 }]
];

const fontNames=['4×6','4×8','5×7','5×9','6×9','6×12','7×11','7×11 · жирный','7×15','7×15 · жирный','8×16','8×16 · жирный'].map(n=>'GSE '+n)
 .concat(['11','11 · узкий','12','13','5×10 · моно','5×11 · моно','6×10 · моно','6×11 · моно','7×12 · высокий','7×12 · низкий'].map(n=>'MCS '+n),
 [12,13,14,16,17,18].flatMap(n=>['Verdana '+n,'Verdana '+n+' · жирный']));

function nativeHotkeys(){
 return nativeKeyGroups.flatMap(([label,commands])=>[group(label),...Object.entries(commands).map(([id,name])=>binding('key_'+id,name,0))]);
}
function directInputName(vk){
 const n=vk&255;
 const directions=['Влево','Вправо','Вверх','Вниз'];
 const label=n<4?directions[n]:n<8?'Крестовина · '+directions[n-4]:n<41?'Кнопка '+(n-7):
   n>=49&&n<=52?['↙','↘','↖','↗'][n-49]:'Ось '+(['Z','R','U','V','X','Y','Z'][Math.floor((n-(n>=53?45:41))/2)]||'')+((n&1)?'−':'+');
 return 'Геймпад '+(1+((vk>>8)&15))+' · '+label;
}
function keyLabel(packed){
 const vk=packed&65535,mods=packed>>>16;
 if(!vk||vk===27||vk===255)return 'Не задано';
 const labels={8:'Удаление',9:'Tab',13:'Ввод',16:'Shift',17:'Ctrl',18:'Alt',19:'Пауза',32:'Пробел',
  33:'Страница вверх',34:'Страница вниз',35:'Конец',36:'Начало',37:'←',38:'↑',39:'→',40:'↓',
  44:'Снимок экрана',45:'Вставка',46:'Удалить',160:'Левый Shift',161:'Правый Shift',
  162:'Левый Ctrl',163:'Правый Ctrl',164:'Левый Alt',165:'Правый Alt',186:';',187:'=',188:',',189:'−',190:'.',191:'/',192:'`',219:'[',220:'\\',221:']',222:"'"};
 const name=vk>=32768?directInputName(vk):labels[vk] || (vk>=96&&vk<=105?'Цифр. '+(vk-96):
  vk>=112&&vk<=135?'F'+(vk-111):vk>=48&&vk<=90?String.fromCharCode(vk):'Клавиша '+vk);
 return [mods&2?'Ctrl':'',mods&1?'Alt':'',mods&4?'Shift':'',name].filter(Boolean).join(' + ');
}
