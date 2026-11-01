"""The story «Колобок и Кощеева смерть» (docs/scenario.md) laid over the screens of regions.py and halloween.py.

The screens are built first; here their levels get the quest objects of their Items layer (Quest.cpp):
    item   a thing lying about (items.py), taken with ENTER
    use    a place where ENTER gives, uses, crafts or says something: needs (taken from the bag),
           keeps (must be in the bag), coins, requires (flags), gives, flag, say, who, text, done, after,
           notice (a condition: while it holds a "!" over the place calls the hero, e.g. a sign to read)
    prop   a big picture of an item, solid or not, shown while showIf holds
    qdoor  a door that opens by the story; loop: a screen edge that leads back (the Leshy's circles)
and the people get showIf / peaceIf / text2If + text2. Conditions: "a,!b,@item", "a|b".
Also the inside of Baba Yaga's hut, a screen of its own.
"""
import build_world as b
import people

GROUND = b.GROUND_ROW * 16
STAND = b.STAND


class Level:
    """The Items layer of a built level, to add quest objects to."""

    def __init__(self, level):
        self.level = level
        self.items = next(l for l in level['layers'] if l['name'] == 'Items')['objects']
        hero = next(l for l in level['layers'] if l['name'] == 'Hero')['objects']
        self.next_id = max([o['id'] for o in self.items + hero] + [0]) + 1

    def add(self, type_, name, x, y, w, h, **props):
        obj = {'id': self.next_id, 'name': name, 'type': type_, 'x': x, 'y': y, 'width': w, 'height': h,
               'rotation': 0, 'visible': True, 'properties': [prop(n, v) for n, v in props.items() if v is not None]}
        self.next_id += 1
        self.level['nextobjectid'] = self.next_id + 1
        self.items.append(obj)
        return obj

    def item(self, item, x, feet, show=None):
        """An item lying with its bottom middle at (x, feet)."""
        return self.add('item', item, x - 8, feet - 16, 16, 16, item=item, showIf=show)

    def use(self, name, x0, y0, x1, y1, **props):
        return self.add('use', name, x0, y0, x1 - x0, y1 - y0, **props)

    def prop(self, item, x, y, w, h, solid=False, show=None):
        return self.add('prop', item, x, y, w, h, item=item, solid=solid or None, showIf=show)

    def wall(self, x, y, w, h, show=None):
        """An invisible wall: the leaves of the giant turnip, the bear's bulk."""
        return self.add('prop', '', x, y, w, h, item='', solid=True, showIf=show)

    def loop(self, edge, unless, target, spawn, who, text):
        return self.add('loop', '', 0, 0, 1, 1, edge=edge, unless=unless, target=target, spawnX=spawn[0],
                        spawnY=spawn[1], who=who, text=text)

    def npc(self, key, x0, x1, feet, name=None, **extra):
        obj = {'id': self.next_id, 'name': name or people.PEOPLE[key]['name'], 'type': 'npc', 'x': x0,
               'y': feet - 16, 'width': max(1, x1 - x0), 'height': 16, 'rotation': 0, 'visible': True,
               'properties': people.traits(key, extra)}
        self.next_id += 1
        self.level['nextobjectid'] = self.next_id + 1
        self.items.append(obj)
        return obj

    def person(self, name):
        """A character already on the screen, by its shown name."""
        return next(o for o in self.items if o['type'] == 'npc' and o['name'] == name)

    def patch(self, name, **props):
        obj = self.person(name)
        keep = [p for p in obj['properties'] if p['name'] not in props]
        obj['properties'] = keep + [prop(n, v) for n, v in props.items() if v is not None]

    def door_to(self, target):
        return next(o for o in self.items if o['type'] == 'door' and
                    any(p['name'] == 'target' and p['value'] == target for p in o.get('properties', [])))


def prop(name, value):
    kind = 'bool' if isinstance(value, bool) else 'int' if isinstance(value, int) else \
        'float' if isinstance(value, float) else 'string'
    return {'name': name, 'type': kind, 'value': value}


def around(x, w=16, top=GROUND - 36, bottom=GROUND):
    """A use rect around a standing character at x."""
    return x - w, top, x + w, bottom


# ---------------------------------------------------------------- the village and the oak meadow

def meadow(q, m, oak):
    q.use('ded_sol', *around(252), who='Дед', gives='sol',
          done='Возьми соль, Колобок.|Служивый у костра на опушке|кашу варить затеял - снеси ему.',
          after='Катись, катись, Колобок!|Собери смерть Кощееву.')
    # Baba's stove: a decoy bun for the fox, then the tow for spinning, then the pies for the bear
    q.use('obmanka', *around(312), who='Баба', needs='muka,smetana', gives='obmanka',
          text='Испеку тебе братца-обманку -|Лисе подсунуть. Неси муки|да сметаны!',
          done='Вот тебе колобок-обманка!|Румяный, точь-в-точь ты.|Лисе его брось.')
    q.use('kudel', *around(312), who='Баба', requires='obmanka', gives='kudel',
          done='И кудельку возьми -|Кикимора на болоте|клубочек спрядёт, коли веретено найдёшь.')
    q.use('korob', *around(312), who='Баба', requires='kudel', gives='korob',
          done='А вот короб с пирожками.|Медведь на перевале до них охоч -|залезь в короб, он и пронесёт.',
          after='Ступай, Колобок, ступай.|Лисе не верь!')
    q.item('krupa', 360, GROUND)
    q.item('zerno', 408, GROUND)
    # the chest on chains in the oak's ring: the axe breaks the chains, a hare jumps out
    ring = [2 + c for c in oak['ring_cols']]
    cx = (ring[-1] + 1) * 16 - 4
    deck = round(oak['deck_y'])
    q.prop('sunduk', cx - 22, deck - 22, 22, 22, show='!sunduk')
    q.use('sunduk', cx - 30, deck - 30, cx + 4, deck, keeps='topor', who='Колобок',
          text='Сундук на цепях висит на дубе.|Голыми руками не открыть...',
          done='Хрясь топором по цепям!|Сундук раскрылся - а из него заяц!|Прыг - и умчался в горы.',
          after='Пустой сундук. Заяц убежал в горы.')


def meadow_edge(q, m):
    q.npc('sluzhivy', 448, 448, GROUND, text2If='kasha',
          text2='Эх, славная каша вышла!|Топор-то бери, мне не к спеху.')
    q.use('kasha', *around(448), who='Служивый', needs='krupa,sol,maslo', gives='topor',
          text='Сварю кашу из топора!|Только крупы бы, соли|да маслица крынку...',
          done='Ай да каша - из одного топора!|Топор забирай - пригодится.|Сундук на цепях им разрубишь.',
          after='Сыт, доволен. Счастливого пути!')
    q.item('maslo', 120, GROUND)
    q.item('muka', 344, 97)


def meadow_creek(q, m):
    q.item('vedro', 120, GROUND)
    q.item('smetana', 190, GROUND)
    q.use('pond', 244, GROUND - 40, 284, GROUND, needs='vedro', gives='vedro_vody', requires='!shchuka',
          repeat=True, who='Колобок', text='Чистый пруд. Ведро бы сюда...', done='Зачерпнул ведро воды.')
    # after Emelya the empty bucket is for swamp water; leftover pond water can be poured out
    q.use('pond_dump', 244, GROUND - 40, 284, GROUND, needs='vedro_vody', gives='vedro', requires='shchuka',
          repeat=True, who='Колобок',
          text='Емелю водой уже поднял.|Пустое ведро сгодится в лесу, у болота.',
          done='Вылил воду. В лесу из болота наберёшь.')
    q.patch('Емеля', text2If='shchuka',
            text2='Щука мне желание оставила -|позовёшь её у воды,|скажешь: по щучьему велению!')
    q.use('emelya', *around(232, 14), who='Емеля', needs='vedro_vody', gives='vedro', flag='shchuka',
          text='Хрр... Не будите... Хрр...|(Емелю бы водой окатить)',
          done='Бр-р-р! Проснулся!|Сбегал к проруби, поймал щуку -|а она: отпусти, исполню желание!|Отпустил. Желание за тобой, Колобок.|Ведро возьми - в лесу у болота пригодится.',
          after='По щучьему велению,|по моему хотению... Хрр...')
    # the giant turnip has grown over the road to the forest
    q.npc('myshka', 536, 536, GROUND, showIf='!repka')
    q.prop('repka', 566, 134, 74, 74, show='!repka')
    q.wall(600, 0, 40, GROUND, show='!repka')
    q.use('repka', 520, GROUND - 80, 640, GROUND, needs='zerno', gives='repka', who='Мышка',
          text='Выросла репка большая-пребольшая,|дорогу в лес загородила!|Тянут-потянут - вытянуть не могут.|Мне бы зёрнышко - я помогу!',
          done='Дед за репку, Баба за деда,|внучка за бабку, Жучка за внучку,|кошка за Жучку, мышка за кошку -|тянут-потянут... вытянули репку!')


# ---------------------------------------------------------------- the dark forest

def darkforest(q, m):
    q.use('boloto_voda', 150, GROUND - 40, 184, GROUND, needs='vedro', gives='boloto_voda', repeat=True,
          who='Колобок', text='Болотная водица. Зачерпнуть бы...', done='Набрал болотной воды.')
    q.item('mukhomor', 472, GROUND)


def darkforest_thicket(q, m):
    q.npc('gus', 584, 584, GROUND, text2If='gusi', text2='Га-га! Спасибо за репку!')
    q.use('gusi', *around(584), who='Гуси-лебеди', needs='repka', gives='pero',
          text='Га-га-га! Голодно нам...|Репки бы сладкой!',
          done='Га-га! Вкусная репка!|Держи пёрышко гуся-лебедя -|Яге в зелье сгодится.')


def darkforest_glade(q, m):
    q.patch('Баба-Яга', peaceIf='yaga_friend', text2If='yaga_friend',
            text2='Катись, Колобок, не трону!|Подсказку хочешь - плати у котла.')
    hut = 328
    q.npc('izba_zad', hut, hut, GROUND, showIf='!izba')
    q.npc('izba', hut, hut, GROUND, showIf='izba')
    q.use('izba', hut - 40, GROUND - 48, hut + 40, GROUND, who='Избушка',
          say='Избушка-избушка,|стань к лесу задом,|ко мне передом!',
          done='Скрип-скрип... Избушка повернулась!|Дверь отворилась.')
    q.add('qdoor', '', hut - 12, GROUND - 40, 24, 40, target='izba_inside', spawnX=60, spawnY=STAND,
          requires='izba', who='Избушка', locked='(Избушка стоит к тебе задом)')
    q.use('yaga_hint', 520, GROUND - 40, 568, GROUND, requires='yaga_friend', coins=5, repeat=True,
          who='Баба-Яга', text='(Котёл Бабы-Яги булькает)',
          done='За пять монет скажу:|утка в зайце, заяц в сундуке,|сундук на дубе. Топором руби!|А яйцо уронишь - щуку зови.')
    # the signpost at the edge warns about the Leshy until the ball of thread is in the bag
    sign = 39 * 16
    q.use('leshy_sign', sign - 14, GROUND - 40, sign + 14, GROUND, requires='!@klubok', repeat=True,
          notice='!@klubok,!visit_mountains_foot', who='Указатель',
          done='Дальше - владения Лешего!|Кто без клубочка-путеводителя войдёт -|по кругу плутать будет.|Клубочек прядёт Кикимора на болоте.')
    q.use('leshy_sign_ok', sign - 14, GROUND - 40, sign + 14, GROUND, requires='@klubok', repeat=True,
          who='Указатель', done='Клубочек сам тянет вправо -|катись за ним, Леший не тронет!|Там горы.')
    q.loop('right', '@klubok', 'darkforest', (8, STAND), 'Леший',
           'Ау-у! Леший водит по кругу!|Без клубочка-путеводителя|из лесу не выбраться.')


def izba_inside(packer, Map):
    """ИЗБА ЯГИ: her stove, her mortar, her cat and the cauldron where the potion is brewed."""
    import regions
    m = Map(packer)
    for c in range(b.W):
        m.put('Main', b.GROUND_ROW, c, packer.tile('cs_plank'))
        m.put('Main', b.GROUND_ROW + 1, c, packer.tile('cs_plank'))
    m.block('Back', 'cs_door', 12, 1)
    m.door(16, GROUND - 48, 32, 48, 'darkforest_glade', (316, STAND))
    m.block('Back', 'df_cauldron', 12, 22)
    m.block('Back', 'df_shrooms', 12, 6)
    m.platform('df_ledge', 10, 9, 10)
    m.platform('df_ledge', 8, 13, 14)
    m.coin(9, 9)
    m.coin(7, 13)
    m.coin(7, 14)
    m.coin(12, 30)
    m.person('bayun', 470, 470, GROUND)
    m.person('yaga', 260, 420, 120)
    level = m.to_json('izba_inside_bg.png', (60, STAND), '#1a140e',
                      props=[('title', 'ИЗБА ЯГИ'), ('ambient', 'dust'), ('sound', 'night'),
                             ('exitLeft', False), ('exitRight', False)])
    q = Level(level)
    q.patch('Кот Баюн', text='Мяу... Хозяйка велит зелье сварить:|мухомор, болотная вода|да перо гуся-лебедя - в котёл!')
    q.patch('Баба-Яга', hostile=False, text='Фу-фу! Колобком пахнет!|Свари мне зелье в котле -|тогда не съем.',
            text2If='yaga_friend', text2='Уважил старуху, Колобок!|Смерть Кощеева - в игле.')
    q.prop('stupa', 120, GROUND - 30, 30, 30)
    q.use('zelye', 22 * 16 - 8, GROUND - 40, 25 * 16 + 8, GROUND, needs='mukhomor,boloto_voda,pero',
          gives='vereteno', flag='yaga_friend', who='Баба-Яга',
          text='В котёл клади: мухомор,|болотную воду да гусиное перо!',
          done='Ох, наварил! Уважил старуху.|Держи веретено. И слушай:|смерть Кощеева в игле,|игла в яйце, яйцо в утке,|утка в зайце, заяц в сундуке,|а сундук - на дубе!',
          after='Зелье булькает. Яга довольна.')
    return m, level, regions.painting('izba', 0.75)


# ---------------------------------------------------------------- the Navya night

def pumpkins(q, m):
    hay = m.top('hw_haystack', 12)
    q.item('shapka', 20 * 16 + 16, round(hay))
    q.use('pugalo', 168, GROUND - 48, 216, GROUND, needs='shapka', gives='fonar', who='Пугало',
          text='Ветер голову студит...|Шапку бы мне! А я тебе -|тыкву-фонарь. Упыри огня боятся.',
          done='Тепло! Держи тыкву-фонарь.|Упыри у часовни на болоте|от него разбегутся.',
          after='Шапка - загляденье!')


def pogost(q, m):
    q.prop('kolodec', 100, GROUND - 40, 40, 40)
    q.npc('bayun', 156, 156, GROUND, text='Мур-р... Спи, Колобок, спи...|Не пущу к колодцу|с мёртвой водой.',
          text2If='ushi', text2='Мур-р-р... мур-р-р...|(Колобок ничего не слышит!)')
    q.use('ushi', 92, GROUND - 44, 172, GROUND, needs='vosk', who='Колобок',
          text='Кот Баюн мурлычет -|глаза слипаются...|Заткнуть бы уши!',
          done='Залепил уши свечным воском.|Ничего не слышу - и не сплю!')
    q.use('mertvaya', 92, GROUND - 44, 172, GROUND, requires='ushi', gives='mertvaya', who='Колобок',
          done='Зачерпнул мёртвой воды из колодца.|Мёртвая вода раны сращивает.',
          after='Колодец мёртвой воды.')
    q.use('sivka', 404, GROUND - 48, 460, GROUND, gives='uzdechka', who='Сивка-бурка',
          text='(Старая могила богатыря)',
          say='Сивка-бурка, вещая каурка,|встань передо мной,|как лист перед травой!',
          done='Из-под земли - конское ржание!|Уздечку оставил. Позови меня|в горах, у высокого утёса.')


def boloto(q, m):
    q.patch('Кикимора', peaceIf='@kudel|klubok', text2If='@kudel|klubok',
            text2='Кудельку несёшь?|Давай спряду, коли веретено есть!')
    q.use('klubok', 112, GROUND - 40, 216, GROUND, needs='kudel', keeps='vereteno', gives='klubok',
          who='Кикимора', text='Хи-хи! Прялка моя скучает...|Кудели бы да веретено!',
          done='Пряду-пряду, клубок кручу...|Держи клубочек-путеводитель!|Он из лесу Лешего выведет.')
    q.use('upyri', 488, GROUND - 60, 580, GROUND, needs='fonar', gives='vosk', who='Упыри',
          text='Ш-ш-ш! Из часовни шипят упыри:|не подходи, Колобок!|Свечи наши!',
          done='Упыри огня испугались и разбежались!|Свечной воск теперь твой.',
          after='В часовне тихо. Свечи догорают.')


# ---------------------------------------------------------------- the snowy pass

def mountains_foot(q, m):
    q.npc('sivka', 476, 476, GROUND, showIf='sivka', text2If='zhivaya', text2='И-го-го! Скачи дальше, Колобок!')
    q.use('zhivaya', 456, GROUND - 40, 500, GROUND, requires='sivka', keeps='uzdechka', gives='zhivaya',
          who='Сивка-бурка', text='Высоко на утёсе бьёт родник живой воды...|Не допрыгнуть.',
          done='Сивка-бурка взвился к утёсу|и принёс живой воды!|Живая вода мёртвое оживляет.',
          after='Родник на утёсе журчит.')
    q.patch('Заяц', text2If='sunduk,!zayats', text2='Колобок! Слыхал - заяц из сундука|по горам скачет. Помочь поймать?')
    q.use('zayats', *around(408), requires='sunduk', who='Заяц',
          text='Я тебя не съем, Колобок!|Если что - зови, помогу.',
          done='Вон он, заяц из сундука!|Загоню его - лови!|...Ух! Из зайца утка вылетела|и полетела к орлиной скале!',
          after='Утка полетела к орлу на перевал!')


def mountains(q, m):
    q.patch('Медведь', showIf='!medved')
    # the bear is spoken to from a step away, he bites when touched
    q.use('medved', 412, GROUND - 40, 560, GROUND, needs='korob', gives='pirozhok', who='Медведь',
          text='Р-р-р! Кто тут бродит?|Голодный я...',
          done='Ох, пирожки! Отнесу бабушке...|(Медведь взвалил короб и ушёл в лес)|Один пирожок выпал - бери!')
    q.use('medved_repka', 412, GROUND - 40, 560, GROUND, needs='repka', flag='medved', who='Медведь',
          done='Репка! Сладкая!|(Медведь утащил репку в берлогу)')
    q.use('orel', 208, 140, 256, 176, needs='pirozhok', requires='zayats', who='Орёл',
          text='(Орёл сидит на скале|и зорко глядит в небо)',
          done='Спасибо за пирожок!|Орёл взмыл, сбил утку -|из утки выпало яйцо...|и булькнуло в замковый ров!',
          after='Орёл кружит над перевалом.')
    q.npc('kuzma', 580, 580, GROUND, text2If='kuznya', text2='Добрая отмычка вышла!')
    q.npc('demyan', 616, 616, GROUND, text2If='kuznya', text2='Кощееву клетку отопрёт!')
    q.prop('nakovalnya', 588, GROUND - 22, 22, 22)
    q.use('kuznya', 560, GROUND - 40, 636, GROUND, needs='topor', coins=10, gives='otmychka,topor',
          who='Кузьма и Демьян', text='Неси топор да десять монет злата -|скуём отмычку к Кощеевой клетке.',
          done='Бум! Бум! Бум!|Вот тебе отмычка.|И топор назад бери - целёхонек.',
          after='Куём-куём! Заходи ещё.')


# ---------------------------------------------------------------- the castle

def castle_moat(q, m):
    q.patch('Иван-царевич', showIf='ivan', text2If='ivan',
            text2='Спасибо, Колобок, что оживил!|Стрелу снеси царевне-лягушке -|тропа к заводи у указателя.|Ищи сундук на дубе. Яйцо в рву - щуку зови!')
    q.npc('ivan_kamen', 56, 56, GROUND, showIf='!ivan', text2If='ivan_mended',
          text2='...|Камень целый, да не живой.|Живой бы воды!')
    q.use('ivan_mended', *around(56), needs='mertvaya', who='Колобок',
          text='Иван-царевич окаменел!|По камню трещины бегут...',
          done='Мёртвая вода срастила трещины!|Камень целый - да не живой.')
    q.use('ivan', *around(56), requires='ivan_mended', needs='zhivaya', gives='strela', who='Иван-царевич',
          done='Ох, долго же я спал!|Спасибо, Колобок! Вот моя стрела -|снеси её царевне-лягушке,|тропа к заводи у указателя.|Смерть Кощеева в сундуке на дубе -|топором цепи руби!')
    q.use('igla', 376, GROUND - 40, 456, GROUND, requires='orel,shchuka', gives='igla', who='Щука',
          text='(Тёмная вода замкового рва)',
          say='По щучьему велению,|по моему хотению -|щука, достань яйцо!',
          done='Щука вынырнула с яйцом!|Яйцо разбилось - а в нём игла.|Кощеева смерть!',
          after='(Щука плещется в рву)')


def reka(q, m):
    q.npc('sadko', 110, 110, GROUND, text2If='sadko', text2='Гусли-самогуды сами играют -|любого убаюкают.|Хоть Змея Горыныча!')
    q.use('sadko', *around(110), needs='zhemchug', gives='gusli', who='Садко',
          text='Обронил я жемчужину Морского царя...|Вон блестит - на островке за водой.|Принесёшь - гусли отдам.',
          done='Жемчужина Морского царя!|Держи мои гусли-самогуды:|сами играют - любого убаюкают.',
          after='Горыныча на Калиновом мосту|гуслями и усыпи!')
    q.npc('lyagushka', 200, 200, GROUND, text2If='lyagushka',
          text2='Ква! Махни платочком у воды -|через заводь мост и ляжет.')
    q.use('lyagushka', *around(200, 14), needs='strela', gives='platochek', who='Царевна-лягушка',
          text='Ква! Иван-царевич стрелу пустил -|да не нашёл меня в заводи.|Ох, увидеть бы его стрелу...',
          done='Стрела Ивана-царевича! Нашёл-таки!|Возьми мой платочек, Колобок:|махнёшь у воды - мост ляжет.',
          after='Ква! Кланяйся Ивану-царевичу!')
    # the kerchief turns into an embroidered towel over the water: a floor at the ground level
    q.use('most', 276, GROUND - 40, 322, GROUND, needs='platochek', who='Колобок',
          text='Широкая заводь - не перепрыгнуть.|А на островке что-то блестит...',
          done='Махнул платочком -|через заводь лёг мост-рушник!', after='Мост-рушник через заводь.')
    q.wall(318, GROUND, 196, 16, show='most')
    for x in range(318, 512, 30):
        q.prop('most', x, GROUND + 4 - 32, 32, 32, show='most')
    q.item('zhemchug', 600, GROUND)


def kalinov(q, m):
    feet = 12 * 16
    q.npc('gorynych', 400, 400, feet, showIf='!gorynych')
    q.npc('gorynych_son', 400, 400, feet, showIf='gorynych')
    q.wall(340, 0, 8, feet, show='!gorynych')
    q.use('gorynych', 250, feet - 50, 350, feet, keeps='gusli', who='Змей Горыныч',
          say='Гусли-самогуды, играйте!',
          text='Р-р-р! Три головы - три пасти!|Калинов мост мой -|никого к Кощею не пущу!',
          done='Гусли заиграли сами собой...|Одна голова зевнула, другая, третья...|Горыныч захрапел на три голоса!',
          after='Тс-с... Горыныч спит.')


def castle(q, m):
    q.patch('Лиса', showIf='!lisa')
    door = q.door_to('hall')
    door['type'] = 'qdoor'
    door['properties'] += [prop('requires', 'lisa'), prop('who', 'Лиса'),
                           prop('locked', 'Куда, Колобок? Ворота стерегу!|Сядь лучше ко мне на носок...')]
    q.use('lisa', 180, GROUND - 40, 340, GROUND, needs='obmanka', who='Лиса',
          text='Колобок, сядь ко мне на носок|да спой ещё разок!',
          done='Ой, какой румяный колобок!|(Лиса схватила обманку|и умчалась в лес)')


def hall_throne(q, m):
    q.patch('Кощей', showIf='!koschei')
    q.prop('prah', 548, GROUND - 24, 24, 24, show='koschei')
    q.use('koschei', 240, 0, 640, GROUND, needs='igla', who='Кощей', say='Вот твоя смерть, Кощей!|Ломаю иглу!',
          text='Ха-ха-ха! Я бессмертный!|Смерть моя далеко спрятана...',
          done='А-а-а! Смерть моя...|(Кощей рассыпался прахом)', after='')
    q.use('kletka', 420, GROUND - 48, 484, GROUND, requires='koschei', keeps='otmychka', who='Жар-птица',
          text='Колобок! Клетка заперта колдовством.|Одолей Кощея - и отмычкой открой!',
          done='Свобода! Спасибо, Колобок!|Летим к Деду и Бабе - на пир!', win=True)
    q.patch('Жар-птица', text2If='koschei', text2='Кощея нет! Отопри клетку отмычкой!',
            showIf='!kletka')


# ---------------------------------------------------------------- the quests, for the debug jump

# In story order: id, name, where it starts (screen, x), what it brings from the quests before (give, coins),
# what must have happened (requires, a condition), the flags it sets and the condition of it being done.
# Jumping to a quest sets the flags of all the quests before it (assets/hd/quests.json, Quest.cpp).
QUESTS = [
    ('kasha', 'Каша из топора', 'meadow', 172, '', 0, '', 'ded_sol,kasha', 'kasha'),
    ('repka', 'Репка', 'meadow', 380, '', 0, '', 'repka', 'repka'),
    ('shchuka', 'По щучьему велению', 'meadow_creek', 90, '', 0, '', 'shchuka', 'shchuka'),
    ('obmanka', 'Бабина печь: обманка, кудель, короб', 'meadow_edge', 150, '', 0, '', 'obmanka,kudel,korob',
     'korob'),
    ('gusi', 'Гуси-лебеди', 'darkforest_thicket', 440, 'repka', 0, '', 'gusi', 'gusi'),
    ('izba', 'Избушка на курьих ножках', 'darkforest_glade', 240, '', 0, '', 'izba', 'izba'),
    ('zelye', 'Зелье Бабы-Яги', 'darkforest', 155, 'vedro,pero', 0, 'izba', 'yaga_friend', 'yaga_friend'),
    ('klubok', 'Клубочек Кикиморы', 'boloto', 40, 'kudel,vereteno', 0, '', 'klubok', 'klubok'),
    ('les', 'Леший водит', 'darkforest_glade', 540, 'klubok', 0, 'klubok', 'visit_mountains_foot',
     'visit_mountains_foot'),
    ('pugalo', 'Шапка для пугала', 'pumpkins', 60, '', 0, '', 'pugalo', 'pugalo'),
    ('upyri', 'Упыри у часовни', 'boloto', 380, 'fonar', 0, '', 'upyri', 'upyri'),
    ('mertvaya', 'Мёртвая вода', 'pogost', 30, 'vosk', 0, '', 'ushi,mertvaya', 'mertvaya'),
    ('sivka', 'Сивка-бурка', 'pogost', 330, '', 0, '', 'sivka', 'sivka'),
    ('zhivaya', 'Живая вода', 'mountains_foot', 380, 'uzdechka', 0, 'sivka', 'zhivaya', 'zhivaya'),
    ('medved', 'Маша и медведь', 'mountains', 380, 'korob', 0, '', 'medved', 'medved'),
    ('kuznya', 'Кузьма и Демьян', 'mountains', 420, 'topor', 10, 'medved', 'kuznya', 'kuznya'),
    ('ivan', 'Каменный Иван-царевич', 'castle_moat', 120, 'mertvaya,zhivaya', 0, '', 'ivan_mended,ivan', 'ivan'),
    ('sunduk', 'Сундук на дубе', 'meadow', 150, 'topor', 0, '', 'sunduk', 'sunduk'),
    ('zayats', 'Заяц из сундука', 'mountains_foot', 300, '', 0, 'sunduk', 'zayats', 'zayats'),
    ('orel', 'Орёл и утка', 'mountains', 100, 'pirozhok', 0, 'zayats', 'orel', 'orel'),
    ('igla', 'Яйцо и игла', 'castle_moat', 360, '', 0, 'orel,shchuka', 'igla', 'igla'),
    ('lyagushka', 'Царевна-лягушка', 'reka', 150, 'strela', 0, 'ivan', 'lyagushka', 'lyagushka'),
    ('most', 'Мост-платочек', 'reka', 240, 'platochek', 0, 'lyagushka', 'most', 'most'),
    ('sadko', 'Садко и жемчужина', 'reka', 250, '', 0, 'most', 'sadko', 'sadko'),
    ('gorynych', 'Змей Горыныч на Калиновом мосту', 'kalinov', 100, 'gusli', 0, 'sadko', 'gorynych', 'gorynych'),
    ('lisa', 'Лиса у ворот', 'castle', 100, 'obmanka', 0, '', 'lisa', 'lisa'),
    ('koschei', 'Смерть Кощеева', 'hall_throne', 60, 'igla', 0, 'lisa', 'koschei', 'koschei'),
    ('kletka', 'Клетка Жар-птицы: финал', 'hall_throne', 384, 'otmychka', 0, 'koschei', 'kletka', 'kletka'),
]


def save(out):
    import json
    quests = [{'id': i, 'name': n, 'screen': s, 'x': x, 'y': STAND, 'give': g, 'coins': c, 'requires': r,
               'sets': f, 'done': d} for i, n, s, x, g, c, r, f, d in QUESTS]
    with open(f'{out}/quests.json', 'w', encoding='utf-8') as f:
        json.dump({'quests': quests}, f, ensure_ascii=False, indent=1)


# ---------------------------------------------------------------- all of it

def apply(screens, packer, Map, oak):
    """Lays the story over screens (name -> (map, level)) and adds the new ones (name -> (map, level, backdrop))."""
    lay = {
        'meadow': lambda q, m: meadow(q, m, oak), 'meadow_edge': meadow_edge, 'meadow_creek': meadow_creek,
        'darkforest': darkforest, 'darkforest_thicket': darkforest_thicket, 'darkforest_glade': darkforest_glade,
        'pumpkins': pumpkins, 'pogost': pogost, 'boloto': boloto,
        'mountains_foot': mountains_foot, 'mountains': mountains,
        'castle_moat': castle_moat, 'reka': reka, 'kalinov': kalinov, 'castle': castle, 'hall_throne': hall_throne,
    }
    for name, fill in lay.items():
        if name in screens:
            m, level = screens[name]
            fill(Level(level), m)
        else:
            print(f'  quests: no screen {name}')
    return {'izba_inside': izba_inside(packer, Map)}
