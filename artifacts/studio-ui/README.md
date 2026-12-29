# DeSmuME Studio

[Скачайте автономный макет](https://github.com/Obsida/desmume/releases/latest/download/DeSmuME-Studio.html) и откройте его прямо с диска. Все стили, значки и иллюстрации встроены в HTML. Для просмотра достаточно браузера.

## Что показать

В верхней панели нажмите **Компоненты**. В каталоге есть элементы управления, состояния окна, диалоги, 12 разделов настроек, 19 вкладок инструментов и палитра со значками. Стрелка слева в заголовке открытого из каталога окна вернёт к его разделу.

- В игровом окне нажмите на карту и измените масштаб. Пустой слот сохраняет время сессии, положение метки и масштаб. Заполненный слот восстанавливает их. Shift и нажатие перезаписывают слот.
- Через шестерёнку откройте «Экраны». Здесь можно выбрать раскладку, поменять дисплеи местами, повернуть их или включить центральное расположение второго экрана с таймером над ним.
- В разделе «Оформление» доступны семь тёмных тем и две светлые. Нажмите миниатюру для просмотра. «Отмена» вернёт прежние цвета, а «Применить» закрепит выбор.
- Пробел ставит игру на паузу. F5 и F7 записывают и загружают активный слот. F11 включает полный экран. Esc закрывает диалог или возвращает оконный режим.
- Для прямого открытия нужного состояния добавьте к имени HTML в адресной строке `#components`, `?view=empty`, `?view=paused`, `?view=fullscreen`, `?view=tools` или `?settings=audio`.

## Границы прототипа

Состояния и настройки сохраняются в памяти вкладки до перезагрузки. ROM и другие пользовательские файлы используются только по имени. Метрики, запись, звуковые устройства, ядро, отладчик и Lua представлены на демонстрационных данных. Команда «Снимок» в автономной версии скачивает исходный PNG с двумя иллюстрациями.

## Исходники

- [index.html](index.html) содержит структуру окна. Исходную версию тоже можно открыть в браузере из этой папки.
- [studio.css](studio.css) и [panels.css](panels.css) задают темы, компоновку и оформление элементов управления.
- [studio.js](studio.js) управляет сессией, меню, экранами и слотами.
- [settings.js](settings.js) описывает параметры и формы. [panels.js](panels.js) содержит диалоги, каталог и инструменты.
- [themes.js](themes.js) содержит общие палитры для HTML и Windows. После изменений обновите ресурсы командами `node build.cjs` и `node native.cjs --web`, затем пересоберите приложение.
- [icons.js](icons.js) содержит значки Lucide и лицензии Lucide и Feather.
- [windvale.png](windvale.png) содержит два кадра вымышленной игры. Использован встроенный инструмент ImageGen.

Команда `node artifacts/studio-ui/build.cjs` из корня проекта пересобирает автономную версию без внешних зависимостей.

## Запрос для создания иллюстраций

```text
Use case: stylized-concept. A production pixel art SPRITE SHEET with just two separate in-game landscape frames, stacked vertically, for an original dual-screen fantasy adventure called Windvale. Portrait canvas EXACTLY 1024 wide by 1536 high. Each panel is landscape 4:3 (1024x768), full bleed. The ONLY dividing line is the immediate scene change at EXACTLY halfway down. No gap or black line, no frame, no device, no text, no HUD, no numbers, no hearts, no graphic overlays. Dense, gorgeous, meticulously placed pixel clusters with clearly visible square pixels like 320x240 game scaled up nearest-neighbor. Evocative hand-crafted 16-bit pixel art, detailed and readable. Clean silhouettes. Bright sunlit saturated color. This is pixel art, NOT a painting, no blurry brushwork.
UPPER HALF, from y 0 to y 767: the most beautiful hero gameplay shot of a magical sunny highland adventure. A small but visually distinct heroic explorer sprite seen FROM BEHIND, in a brilliant vermilion red hood, scarlet cape and long red scarf blowing to the LEFT, brown leather backpack and boots, tiny silver sword at side, standing on the very edge of a jutting sunlit grassy cliff in lower middle left (at 42% across, feet at 81% height OF THIS PANEL, character 22% of THIS PANEL height). Looking into a vast spectacular valley. Foreground vivid lime green grass, little yellow and white flowers and some broken stonework, branches of one huge shady emerald leafy tree framing LEFT edge. A beautiful winding bright cyan river through the deep green valley far below, stone arch bridge crossing, a few tiny red roofs along the water, waterfalls tumbling down verdant cliffs to the right. Focal point across the valley, a distinct tall fairytale white castle with many blue conical towers and tiny red pennants gleaming in the sunlight on a high mountainside right of center. Layered cool turquoise mountains behind. Sunny deep blue sky with towering billowing bright white clouds and scattered tiny white birds. A sense of depth, extraordinary light, adventure. Keep upper left corner simple and darker blue/green. No type or icons.
LOWER HALF, from y 768 to y 1535: complementary completely different view, a perfectly top-down overhead 16-bit RPG world MAP of this same valley. No sky, no horizon, no character. Big simplified forms, readable at a small size. A very winding turquoise blue river from top left zigzagging through the middle flowing out to bottom right. Two little wooden bridges, golden tan dirt paths winding between a small red-roofed village bottom left and the tiny blue-roofed castle at upper right. Lighter soft green meadow clearings, darker tiny clusters of stylized round green trees, miniature rocky mountain tile clusters in corners, detailed like a hand-designed cozy pixel art overworld. Muted soft sage and moss greens, pale ochre, turquoise. Map fills its entire half, no labels, no outline, NO UI elements or markers. Both full bleed panels must be exactly the same height, edge to edge. Entire canvas tall 2:3.
```
