# Empire at War Access

Мод доступности для Star Wars: Empire at War (дополнение Forces of Corruption): незрячие играют в стратегию по «Звёздным войнам» с экранным диктором, с клавиатуры, без мыши.

English version below.

## Версия игры

- Нужна Star Wars Empire at War: Gold Pack из Steam: [страница игры](https://store.steampowered.com/app/32470/). Мод работает в дополнении Forces of Corruption, на нём же построены все большие модификации.
- Проверено на последней версии игры, StarWarsG.exe 1.121.13.7360 (патч октября 2024 года). В другой версии мод не включится.
- Базовая игра без дополнения (папка GameData) пока не озвучивается.
- Издание из GOG не проверялось.

## Что это

- Мод подключается к игре и озвучивает её через экранный диктор с помощью библиотеки Prism. Проверено с NVDA.
- Мод говорит на русском и английском. Тексты игры (названия, меню, задания) звучат на том языке, на котором их показывает игра.
- Вместе с модом ставится лаунчер: доступное окно, где выбирают модификации, подписываются на них в мастерской Steam и запускают игру.
- Это первая тестовая версия. О проблемах пишите во вкладке [Issues](https://github.com/blindadventurer/EmpireAtWarAccess/issues).

## Что уже умеет

- Меню: главное меню, схватка, галактическое завоевание, кампании, настройки, загрузка и сохранение. Читаются списки, флажки, ползунки и подсказки.
- Сканер в бою: что вокруг, по категориям: враги, свои, прочие, точки, цели. С расстоянием, направлением и подробностями.
- Приказы без мыши: идти, атаковать, идти с боем, отступить. После приказа отряд сам охраняет позицию.
- Стройка и найм: на планете, на заводе, на космической станции и на площадках для турелей. Мод говорит, чего не хватает.
- Резерв: высадка подкреплений в наземном и космическом бою.
- Описание юнита: класс, против кого силён, к кому уязвим, здоровье, щиты, скорость.
- Способности выделенных юнитов и героев.
- Галактическая карта: планеты по категориям, отправка флотов и армий, вторжение, выбор между своим боем и автоматическим расчётом, коррупция Консорциума Занна.
- Задания: что нужно сделать сейчас, и помощник, который сам отдаёт приказ на цель.
- Реплики персонажей, сообщения и вступительные тексты.

## Что проверено, а что нет

- Незрячий игрок проверил в игре: меню, наземную и космическую схватку, стройку и найм, резерв, галактическую карту, отправку флотов и бой за планету.
- Проверено только разработчиком, игрок ещё не проходил: способности, задания и помощник по заданиям, начало кампании Консорциума Занна (первая миссия и несколько следующих).
- Дальше по кампании Занна и в кампаниях базовой игры мод не проверялся.
- Из модификаций запускались Unofficial Forces of Corruption Patch, Fall of the Republic и Empire at War Remake 5.0. Остальные должны работать, потому что мод читает названия из самой игры, но мы их не проверяли.
- Меню чёрного рынка сделано по коду игры и в игре ещё не проверено.
- Английская речь мода новая, её пока никто не слышал в долгой игре.
- Сетевая игра не проверялась.

## Установка

1. Скачайте EmpireAtWarAccess-Setup.exe из раздела [Releases](https://github.com/blindadventurer/EmpireAtWarAccess/releases) и закройте игру.
2. Запустите его. Windows может предупредить о неизвестном издателе: выберите «Подробнее», затем «Выполнить в любом случае». Согласитесь на права администратора: они нужны для записи в папку игры.
3. Установщик сам найдёт игру и предложит установить мод. Нажмите Enter: он скачает последнюю версию и поставит её.
4. На рабочем столе появится ярлык Empire at War Access. Это лаунчер. Запустите игру из него или из Steam, пункт Forces of Corruption.
5. При запуске вы услышите «Мод доступности загружен».

Запустите тот же файл ещё раз, чтобы обновить мод, удалить его или собрать журналы. Если после обновления игры мод молчит, тоже запустите установщик ещё раз.

### Установка вручную

1. Скачайте архив EmpireAtWarAccess из раздела Releases и закройте игру.
2. Найдите папку игры. В Steam: свойства игры, «Установленные файлы», «Обзор». В ней есть папка corruption.
3. Распакуйте архив прямо в папку corruption. В ней появятся файл winmm.dll и папка scripts.
4. Лаунчер лежит в corruption\scripts\EawAccess\launcher, файл EawLauncher.exe.

## Удаление

Запустите EmpireAtWarAccess-Setup.exe и выберите «Удалить мод». Вручную: удалите из папки corruption файл winmm.dll, файл scripts\EawAccess.asi и папку scripts\EawAccess, а с рабочего стола ярлык. Настройки лаунчера хранятся отдельно, в папке %LOCALAPPDATA%\EawAccessLauncher: её тоже можно удалить.

## Лаунчер

В окне две вкладки, между ними Ctrl+Tab. По полям ходите клавишей Tab.

### Запуск игры

- Список модов: стрелки выбирают, пробел включает один мод. Первый пункт: обычная игра, без модов.
- Список сабмодов, то есть дополнений к выбранному моду: пробел включает и выключает каждый. Порядок запуска лаунчер составляет сам.
- Описание мода, дата обновления и размер.
- Язык мода и лаунчера: автоматически, русский или английский.
- Enter: запустить игру. F5: обновить список.

### Каталог мастерской

- Разделы: дополнения к включённому моду, большие моды, популярное, новое, только оформление и другие. К отобранным модам есть наши заметки.
- «Подписаться вместе с обязательными»: лаунчер сам добавит моды, без которых выбранный не работает. Скачивает их Steam, лаунчер говорит, как идёт загрузка. F2: состояние загрузок.
- «Отписаться и удалить»: убрать мод и его файлы. Эта кнопка новая и мало проверена.
- Для каталога нужен запущенный Steam. Пока каталог загружается, Steam показывает, что вы в игре.

## Язык

- По умолчанию мод говорит по-русски, если Windows на русском или русские тексты стоят в самой игре; иначе по-английски. Поменять можно в лаунчере, новый язык включится при следующем запуске игры и лаунчера.
- Официального русского языка в Steam-версии нет. Русские тексты и озвучку 1С собрали игроки: руководство Steam [«Русификатор (исправленный)»](https://steamcommunity.com/sharedfiles/filedetails/?id=3110753720). Он заменяет файлы игры, поэтому сначала сделайте их копию. Мод его не содержит.

## Клавиши

Буквы указаны для русской раскладки, в скобках та же клавиша в английской. F1 в игре читает клавиши для того места, где вы сейчас.

### Меню

- Стрелки вверх и вниз: все пункты подряд.
- Tab и Shift+Tab: только настройки: списки, флажки, ползунки.
- Page Down и Page Up: только кнопки. End: последняя кнопка, обычно «Начать игру» или «Принять».
- Enter или пробел: нажать. На списке Enter открывает его: стрелки читают варианты, буква переводит к варианту на эту букву, Enter выбирает, Escape закрывает без изменений.
- Влево и вправо: двигать ползунок.
- Home: повторить.

### Галактическая карта

- Page Down и Page Up: планеты. С Ctrl: категория: свои, вражеские, нейтральные, все, мои силы.
- Home: о планете. End: подробно.
- F2: стройка на выбранной планете.
- F4: армии и флоты. Стрелки выбирают, пробел отмечает несколько, Enter переходит к выбору планеты, ещё раз Enter отправляет. На вражескую планету это вторжение. End: способность отряда у планеты.
- Когда начинается битва: Enter — сражаться самому, Shift+Enter — автоматический расчёт.
- Ъ (правая квадратная скобка): задания. Tab: окно заданий кампании.
- Х (левая квадратная скобка): кредиты.

### Бой: сканер

- Page Down и Page Up: следующий и предыдущий объект.
- С Ctrl: категория. С Shift: подкатегория.
- Home: повторить. End: подробно, а на цели — что с ней делать.
- Ctrl+Home: камера к объекту.
- Ю (точка) или Enter: выделить свой объект; с Shift — добавить к выделенным.

### Бой: приказы

- Ctrl+End: выделенные идут к объекту или атакуют только его.
- Delete: идут к объекту с боем, бьют всех врагов по пути.
- Shift+End: идти в центр экрана; Ctrl+Shift+End — с боем. Камеру двигают стрелки.
- Backspace: камера к последнему нападению на вас.
- У (E): отступить из боя.

### Бой: стройка, резерв, задания

- F2: стройка на заводе, станции или площадке под сканером. Enter заказывает, End описывает юнит.
- F3: резерв. Влево и вправо — сколько высадить, пробел — все или ни одного, Enter — высадить, Shift+Enter — весь резерв.
- Э (апостроф): способности выделенных.
- Х (левая квадратная скобка): кредиты, лимит войск, резерв, очки победы.
- Ъ (правая квадратная скобка): задания. С Shift: помощник по заданиям. С Ctrl: читать реплики персонажей или нет.
- Пробел: кинокамера самой игры, Escape выключает её.

### Тренировка

- Ctrl+Shift+F9: меню тренировки: добавить кредиты, а в бою сделать свои войска неуязвимыми. Стрелки выбирают, Enter применяет. Только для одиночной игры.

## Как сообщить об ошибке

1. Запустите EmpireAtWarAccess-Setup.exe и выберите «Собрать журналы для сообщения об ошибке». Игру закрывать не обязательно.
2. В папке «Загрузки» появится один zip-файл: журналы мода и лаунчера, последние дампы вылетов, версии игры и мода. Он сразу копируется, поэтому в чате или письме достаточно нажать Ctrl+V.
3. Напишите, что вы делали и что пошло не так, и приложите файл во вкладке [Issues](https://github.com/blindadventurer/EmpireAtWarAccess/issues).

Установщик сам ничего не отправляет. Имя пользователя Windows в текстовых файлах скрыто, но в дампах вылетов оно может встретиться. Сохранения в файл не входят.

Журнал самого мода: corruption\scripts\EawAccess.log.

## Сборка из исходников

- Нужны Visual Studio с инструментами C++ для x64 и .NET 10 SDK для лаунчера.
- build.ps1 собирает загрузчик build\EawAccess.asi и ядро build\EawAccessCore.dll, с параметром -Launcher ещё и лаунчер.
- deploy.ps1 собирает и копирует мод в игру. Путь к игре записан в начале файла.
- make_release.ps1 собирает архив релиза и установщик в папку release.
- src\phrases.inc и src\launcher\Strings.cs: все фразы мода и лаунчера на двух языках.
- tools\installer: исходник установщика, его сборка и проверка.
- NOTEBOOK.md и папка notes: рабочий журнал проекта. В них есть спойлеры.

## Лицензия

MIT, см. LICENSE. Prism распространяется по лицензии MPL-2.0, Ultimate ASI Loader по лицензии MIT, MinHook по лицензии BSD.

Star Wars: Empire at War принадлежит Lucasfilm и Petroglyph Games. Этот проект с ними не связан.

---

# Empire at War Access (English)

An accessibility mod for Star Wars: Empire at War (the Forces of Corruption expansion): blind players play the strategy game with a screen reader and a keyboard, without a mouse.

## Game version

- You need Star Wars Empire at War: Gold Pack from Steam: [store page](https://store.steampowered.com/app/32470/). The mod works in the Forces of Corruption expansion, which all big game mods are built on.
- Tested on the latest game version, StarWarsG.exe 1.121.13.7360 (the October 2024 patch). In another version the mod stays off.
- The base game without the expansion (the GameData folder) is not spoken yet.
- The GOG edition has not been tested.

## What it is

- The mod hooks into the game and speaks it through your screen reader with the Prism library. Tested with NVDA.
- The mod speaks Russian and English. The game's own texts (names, menus, objectives) are read in the language the game shows them in.
- A launcher comes with it: an accessible window to choose game mods, subscribe to them in the Steam Workshop and start the game.
- This is the first test version. Please report problems in [Issues](https://github.com/blindadventurer/EmpireAtWarAccess/issues).

## Features

- Menus: main menu, skirmish, Galactic Conquest, campaigns, options, load and save, with lists, check boxes, sliders and tooltips.
- Battle scanner by category: enemies, own, others, points, goals, with distance, direction and details.
- Orders without the mouse: move, attack, attack-move, retreat. After an order the group guards its position.
- Building and recruiting on planets, factories, the space station and build pads. The mod says what is missing.
- Reserve: landing reinforcements in land and space battles.
- Unit descriptions: class, strong against, weak against, health, shields, speed.
- Abilities of the selected units and heroes.
- Galactic map: planets by category, sending fleets and armies, invasion, fighting yourself or auto-resolve, the Zann Consortium's corruption.
- Objectives: what to do now, and a helper that gives the order for a goal itself.
- Character lines, messages and opening texts.

## What is tested and what is not

- A blind player tested in play: menus, land and space skirmish, building and recruiting, the reserve, the galactic map, sending fleets and a battle for a planet.
- Tested by the developer only: abilities, objectives and the mission helper, the start of the Zann Consortium campaign (the first mission and a few after it).
- The rest of the Zann campaign and the base game's campaigns have not been tested.
- These game mods were started with it: Unofficial Forces of Corruption Patch, Fall of the Republic and Empire at War Remake 5.0. Others should work, because names are read from the game itself, but we have not tested them.
- The black market menu is made from the game's code and has not been met in play yet.
- The mod's English speech is new; nobody has listened to it through a long game yet.
- Multiplayer has not been tested.

## Install

1. Download EmpireAtWarAccess-Setup.exe from [Releases](https://github.com/blindadventurer/EmpireAtWarAccess/releases) and close the game.
2. Run it. Windows may warn about an unknown publisher: choose More info, then Run anyway. Allow administrator rights: they are needed to write into the game folder.
3. The installer finds the game and offers to install the mod. Press Enter: it downloads the newest version and installs it.
4. The desktop gets a shortcut named Empire at War Access. This is the launcher. Start the game from it, or from Steam as Forces of Corruption.
5. When the game starts you hear "Accessibility mod loaded".

Run the same file again to update the mod, remove it or collect logs. If the mod is silent after a game update, run the installer again too.

### Install by hand

1. Download the EmpireAtWarAccess archive from Releases and close the game.
2. Find the game folder. In Steam: the game's Properties, Installed Files, Browse. It holds a folder named corruption.
3. Extract the archive straight into the corruption folder. It then holds winmm.dll and a scripts folder.
4. The launcher is corruption\scripts\EawAccess\launcher\EawLauncher.exe.

## Remove

Run EmpireAtWarAccess-Setup.exe and choose Remove the mod. By hand: delete winmm.dll, scripts\EawAccess.asi and the scripts\EawAccess folder from corruption, and the shortcut from the desktop. The launcher's settings are kept apart, in %LOCALAPPDATA%\EawAccessLauncher; you can delete that folder too.

## The launcher

The window has two tabs, Ctrl+Tab switches between them. Tab moves through the fields.

### Start the game

- Mod list: arrows move, Space turns one mod on. The first item is the plain game without mods.
- Submod list, the add-ons of the chosen mod: Space turns each on or off. The launcher works out the launch order itself.
- Description of the mod, its update date and size.
- Mod and launcher language: automatic, Russian or English.
- Enter starts the game. F5 rescans the list.

### Workshop catalog

- Sections: add-ons for the mod that is on, big mods, popular, new, looks only and others. Chosen mods have our notes.
- Subscribe with the required mods: the launcher adds the mods the chosen one cannot work without. Steam downloads them and the launcher tells you how the download goes. F2: download state.
- Unsubscribe and delete: removes a mod and its files. This button is new and little tested.
- The catalog needs Steam running. While it loads, Steam shows you as in the game.

## Language

By default the mod speaks Russian on a Russian Windows or when the game's own text is Russian, otherwise English. You can change it in the launcher; the new language starts with the next start of the game and the launcher.

## Keys

F1 in the game reads the keys for the place you are in.

### Menus

- Up and Down arrows: all items in a row.
- Tab and Shift+Tab: settings only: lists, check boxes, sliders.
- Page Down and Page Up: buttons only. End: the last button, usually Start or Accept.
- Enter or Space: press. On a list Enter opens it: arrows read the choices, a letter jumps to a choice starting with it, Enter chooses, Escape closes without changes.
- Left and Right: move a slider.
- Home: repeat.

### Galactic map

- Page Down and Page Up: planets. With Ctrl: category: own, enemy, neutral, all, my forces.
- Home: about the planet. End: details.
- F2: build on the chosen planet.
- F4: armies and fleets. Arrows choose, Space marks several, Enter goes on to the target planet, Enter again sends them. At an enemy planet this is an invasion. End: the force's ability at the planet.
- When a battle begins: Enter to fight it yourself, Shift+Enter to auto-resolve.
- Right bracket: objectives. Tab: the campaign's objectives window.
- Left bracket: credits.

### Battle: scanner

- Page Down and Page Up: next and previous object.
- With Ctrl: category. With Shift: subcategory.
- Home: repeat. End: details, and on a goal what to do with it.
- Ctrl+Home: camera to the object.
- Period or Enter: select an own object; with Shift add it to the selection.

### Battle: orders

- Ctrl+End: the selected units go to the object or attack only it.
- Delete: they go to the object fighting every enemy on the way.
- Shift+End: go to the screen centre; Ctrl+Shift+End the same, fighting on the way. The arrows move the camera.
- Backspace: camera to the last attack on you.
- E: retreat from the battle.

### Battle: building, reserve, objectives

- F2: build at the factory, station or pad the scanner is on. Enter orders, End describes the unit.
- F3: reserve. Left and Right: how many to land, Space: all or none, Enter: land them, Shift+Enter: the whole reserve.
- Apostrophe: abilities of the selection.
- Left bracket: credits, unit cap, reserve, victory points.
- Right bracket: objectives. With Shift: the mission helper. With Ctrl: read character lines or not.
- Space: the game's own cinematic camera, Escape turns it off.

### Training

- Ctrl+Shift+F9: training menu: add credits, and in a battle make your troops invulnerable. Arrows choose, Enter applies. Single player only.

## Report a problem

1. Run EmpireAtWarAccess-Setup.exe and choose Collect logs for a bug report. The game may stay open.
2. Downloads gets one zip file: the logs of the mod and the launcher, the newest crash dumps, the versions of the game and the mod. It is copied at once, so Ctrl+V pastes it into a chat or a letter.
3. Write what you were doing and what went wrong, and attach the file in [Issues](https://github.com/blindadventurer/EmpireAtWarAccess/issues).

The installer sends nothing by itself. Your Windows user name is masked in the text files, but crash dumps may still hold it. Saves are not included.

The mod's own log: corruption\scripts\EawAccess.log.

## Build from source

- You need Visual Studio with the C++ tools for x64, and the .NET 10 SDK for the launcher.
- build.ps1 builds the loader build\EawAccess.asi and the core build\EawAccessCore.dll, with -Launcher the launcher too.
- deploy.ps1 builds and copies the mod into the game. The game path is at the top of the file.
- make_release.ps1 builds the release archive and the installer into the release folder.
- src\phrases.inc and src\launcher\Strings.cs: every phrase of the mod and the launcher in both languages.
- tools\installer: the installer's source, its build and its tests.
- NOTEBOOK.md and the notes folder: the working notes. They contain spoilers.

## Licence

MIT, see LICENSE. Prism is under MPL-2.0, Ultimate ASI Loader under MIT, MinHook under BSD.

Star Wars: Empire at War belongs to Lucasfilm and Petroglyph Games. This project is not connected with them.
