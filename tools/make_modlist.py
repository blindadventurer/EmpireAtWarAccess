import json, html, sys
root = sys.argv[1]
d = {o['id']: o for o in json.load(open(root + '/research/mods/details.json', encoding='utf-8'))}
TR, FR = "Thrawn's Revenge", 'Fall of the Republic'
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extra_mods as X


def item(i, desc, needs=None):
    o = d[i]
    t = html.escape(o['title'].replace('–', '-').replace('�', '-'))
    url = 'https://steamcommunity.com/sharedfiles/filedetails/?id=' + i
    meta = 'Подписчиков сейчас: ' + format(o['cur'], ',').replace(',', ' ') + '. Обновлён: ' + o['updated'] + '.'
    if o['size_gb'] >= 0.1:
        meta += ' Размер: ' + str(o['size_gb']).replace('.', ',') + ' ГБ.'
    s = '<h3><a href="' + url + '">' + t + '</a></h3>\n<p>' + html.escape(desc) + '</p>\n'
    if needs:
        s += '<p>Нужен основной мод: ' + html.escape(needs) + '.</p>\n'
    s += '<p>' + meta + ' Номер мода: ' + i + '.</p>\n'
    return s


sections = [
    ('Улучшения обычной игры и классические кампании', [
        ('1548018187', 'Неофициальный патч для «Сил коррупции», с открытым кодом на GitHub. Около 590 исправлений игровых, звуковых и текстовых ошибок; возвращены потерянные реплики героев и юнитов; с версии 2.3 в него входят классические кампании Империи и Повстанцев и галактические завоевания Empire at War (через меню Galactic Conquest). Лучший первый мод.', None),
        ('3117300873', 'Классические кампании Империи и Повстанцев и восемь галактических завоеваний оригинальной Empire at War внутри «Сил коррупции». С августа 2026 года (версия патча 2.3) входит в неофициальный патч выше, поэтому отдельно он нужен, только если играть без патча.', None),
        ('1986042081', 'Forces of Corruption Evolved, версия для обычной игры.', None),
        ('3104461401', 'Новые юниты для обычной игры без смены эпохи.', None),
        ('1235783994', 'Phoenix Rising: расширенная обычная игра.', None),
        ('1156943126', 'Ultimate Galactic Conquest: расширенное галактическое завоевание, без Консорциума Занна.', None),
        ('1968507491', 'Ultimate Empire at War: расширенная обычная игра.', None),
    ]),
    ('Большие моды: новые эпохи, фракции, юниты', [
        ('1125571106', 'Эпоха после битвы при Эндоре, девять фракций. Самый активный мод, обновляется каждый месяц.', None),
        ('1976399102', 'Войны клонов, от той же команды, что Thrawn\'s Revenge.', None),
        ('1129810972', 'Войны клонов, другая команда.', None),
        ('3689306867', 'Remake 5.0, новая официальная версия: переработка оригинальной Империи и Повстанцев. По словам автора, это тестовая и, вероятно, последняя версия: разработчик остался один, часть содержимого не доделана. Звук: тысячи новых звуков, реплик и музыки.', None),
        ('1770851727', 'Remake 4.0, прежняя стабильная версия, больше не обновляется. В описании: переработка звука, почти 9000 новых файлов эффектов, озвучки и музыки. Автор советует играть с её сабмодами.', None),
        ('2894927178', 'Remake 3.5 Revisited: быстрые космические кампании Remake 3.5 с юнитами и картами 4.0, семь кампаний.', None),
        ('3372762649', 'Remake Reforged: отдельная ветка Remake с улучшенным противником, песочницами и сценариями.', None),
        ('1397421866', 'Awakening of the Rebellion: время до «Новой надежды». Больше не обновляется, но стабилен.', None),
        ('3387971722', 'Awakening of the Clone Wars: Войны клонов от авторов Awakening of the Rebellion.', None),
        ('3417277973', 'Revan\'s Revenge: эпоха Старой Республики, ранняя версия от команды Thrawn\'s Revenge.', None),
        ('1463042552', 'Age of Legends: Total Immersion.', None),
        ('1780988753', 'Rise of the Mandalorians: Старая Республика, Империя ситхов и кланы мандалорцев.', None),
        ('3305447985', 'Old Republic at War: Revamped, бета-версия, эпоха Старой Республики.', None),
        ('1130150761', 'Old Republic at War, классическая версия.', None),
        ('1125764259', 'Star Wars Battlefront Commander.', None),
        ('1241979729', 'Alliance Rebellion, переделка для «Сил коррупции».', None),
        ('1173542306', 'Secrets of a Fallen Empire.', None),
        ('1126673817', 'The Clone Wars 4.0: Войны клонов, больше не обновляется.', None),
    ]),
    ('Сабмоды: дополнения к большим модам', [
        ('2083545253', 'Пробивание щитов, для Thrawn\'s Revenge и Fall of the Republic.', TR + ' или ' + FR),
        ('2187062678', 'Новая музыка (RESCORED) для Thrawn\'s Revenge.', TR),
        ('2519685204', 'Огромные карты галактического завоевания для Thrawn\'s Revenge.', TR),
        ('2788173800', 'Обломки и тела остаются на поле боя, Thrawn\'s Revenge.', TR),
        ('2818259533', 'No Cruiser Left Behind для Thrawn\'s Revenge.', TR),
        ('2924019945', 'Thrawn\'s Revenge Unleashed.', TR),
        ('3447786229', 'Rise of the Empire.', TR),
        ('2186809255', 'Новая музыка (RESCORED) для Fall of the Republic.', FR),
        ('3552341259', 'Clone Wars Unchained, крупный сабмод для Fall of the Republic.', FR),
        ('2544515545', 'Огромные карты галактического завоевания для Fall of the Republic.', FR),
        ('2999856791', 'Limitless Heroes: больше героев, Fall of the Republic.', FR),
        ('2792708794', 'Heroes Respawn: герои возрождаются, Fall of the Republic.', FR),
        ('2783933725', 'Обломки и тела остаются на поле боя, Fall of the Republic.', FR),
        ('3437900001', 'Оригинальные голоса боевых дроидов для Fall of the Republic.', FR),
        ('1301047166', 'Сабмод Nojembre для Republic at War.', 'Republic at War'),
        ('2794270450', 'Clone Wars Holdout Factions: главный сабмод Remake 4.0, его советует сам автор Remake.', 'Remake 4.0'),
        ('2100796838', 'Overhaul для Remake.', 'Remake 4.0'),
        ('2775678958', 'Easy Empire для Remake 4.0.9.', 'Remake 4.0'),
        ('3272068410', 'Dark Times 2.0.5 для Awakening of the Rebellion.', 'Awakening of the Rebellion'),
        ('3664004146', 'Enhanced Conflict для Awakening of the Rebellion.', 'Awakening of the Rebellion'),
        ('2630772504', 'Дополнение Rise of Caedus для Age of Legends.', 'Age of Legends'),
    ]),
    ('Лимиты войск, экономика и читы: для тренировки', [
        ('1276917581', 'Увеличенный лимит войск для обычной игры.', None),
        ('1387821023', 'Бесконечный лимит войск для «Сил коррупции».', None),
        ('1338717200', '1 Credit 1 Second Core: ускоренная экономика.', None),
        ('1332872024', '1 Credit 1 Second.', None),
        ('3661482670', 'Включает встроенные читы модов EaWX (кредиты, отключение противника и другое) в дополнительных настройках.', TR + ', ' + FR + " или Revan's Revenge"),
        ('3030112611', 'Бесконечный лимит войск для Thrawn\'s Revenge 3.5.', TR),
        ('2514038678', 'Бесконечный лимит войск для Fall of the Republic 1.5.', FR),
        ('2338236635', 'Лимит войск 300 для Fall of the Republic 1.5.', FR),
        ('2772963099', 'Бесконечный лимит войск для Remake.', 'Remake 4.0'),
    ]),
]

sections[0][1].extend(X.VANILLA)
sections[1][1].extend(X.BIG)
sections[2][1].extend(X.SUBMODS)
sections[3][1].extend(X.CAPS)
sections[0][1].extend(X.VANILLA2)
X.RUSSIAN[1].extend(X.RUSSIAN2)
sections.insert(1, X.RUSSIAN)
sections.insert(4, X.OTHER)

out = ['<!doctype html>\n<html lang="ru">\n<head>\n<meta charset="utf-8">\n<title>Моды для Empire at War: Forces of Corruption</title>\n</head>\n<body>\n',
       '<h1>Моды для Empire at War: Forces of Corruption</h1>\n',
       '<p>Список составлен 29 ноября 2026 года по Мастерской Steam: число подписчиков, даты обновлений и описания взяты из Steam. Все моды работают через «Силы коррупции».</p>\n',
       '<h2>Как пользоваться</h2>\n<ul>\n',
       '<li>Название мода — ссылка на его страницу в Мастерской Steam. Откройте её в браузере, где вы вошли в Steam, и нажмите кнопку «Подписаться» (Subscribe).</li>\n',
       '<li>Steam сам скачает мод. Большие моды весят 15–35 гигабайт, скачивание займёт время.</li>\n',
       '<li>Сабмод работает только вместе со своим основным модом: подпишитесь на оба.</li>\n',
       '<li>Подписаться можно на всё, что нравится: подписка только скачивает мод. Но запускать за раз стоит один основной мод и только те сабмоды, которые прямо пишут, что совместимы друг с другом. Например, авторы Clone Wars Holdouts просят не включать вместе с ним чужие сабмоды.</li>\n',
       '<li>Запускать моды удобнее всего через наш лаунчер «Empire at War с модами» на рабочем столе: он сам находит скачанные моды, подключает сабмоды в нужном порядке и умеет подписываться на моды. Меню Mods в настройках игры, по словам авторов неофициального патча, работает ненадёжно. Вручную: параметр запуска в Steam STEAMMOD= и номер мода; для сабмода сначала номер сабмода, последним основной мод.</li>\n',
       '<li>Русская локализация самой игры (официальная, от 1С, текст и озвучка) не в Мастерской, а в руководстве Steam: см. раздел «Русский перевод».</li>\n',
       '<li>Мод доступности проверен в обычной игре. С каждым большим модом его ещё предстоит проверить.</li>\n',
       '</ul>\n']
count = 0
for title, items in sections:
    out.append('<h2>' + html.escape(title) + '</h2>\n')
    if title == 'Русский перевод':
        out.append('<h3><a href="https://steamcommunity.com/sharedfiles/filedetails/?id=3110753720">'
                   'Русификатор (исправленный): официальная локализация 1С для оригинала и «Сил коррупции»</a></h3>\n'
                   '<p>Это руководство Steam, а не мод Мастерской: архив скачивается по ссылке с Google Диска или '
                   'Яндекс Диска и копируется в папку игры с заменой файлов. Три варианта: только текст (русский текст, '
                   'английская озвучка); звук и текст; звук, текст и правка для «Сил коррупции» (добавлены около 400 '
                   'реплик юнитов, которых не было в русской версии, например Тайбера Занна). Версия 1.1.1 подогнана под '
                   'обновление игры от 22 октября 2024 года. Заменяет английские файлы, поэтому перед установкой нужна '
                   'резервная копия. С модами работает: сама игра будет на русском, а содержимое модов останется '
                   'английским.</p>\n')
        out.append('<p>Есть и украинская локализация обычной игры и дополнения в Мастерской '
                   '(номера 3721000022 и 3720977723).</p>\n')
    for i, desc, needs in items:
        out.append(item(i, desc, needs))
        count += 1
out.append('</body>\n</html>\n')
open(root + '/Моды Empire at War.html', 'w', encoding='utf-8').write(''.join(out))
print('mods:', count)

# The launcher's catalog (src/launcher/catalog.json): the same sections, notes and base names.
cat = []
for title, items in sections:
    for i, desc, needs in items:
        o = d.get(i, {})
        cat.append({'id': i, 'category': title, 'note': desc, 'needs': needs or '',
                    'title': o.get('title', ''), 'size_gb': o.get('size_gb', 0)})
json.dump(cat, open(root + '/src/launcher/catalog.json', 'w', encoding='utf-8'), ensure_ascii=False, indent=0)
print('catalog:', len(cat))
