#!/usr/bin/env python3
"""Генератор красивых карт для Dizzy - исправленная версия"""

import json

def create_map(filename, background, tiles_data, width=40, height=15):
    """Создать Tiled JSON карту"""
    map_data = {
        "backgroundcolor": background,
        "compressionlevel": -1,
        "height": height,
        "infinite": False,
        "layers": [{
            "data": tiles_data,
            "height": height,
            "id": 1,
            "name": "Main",
            "opacity": 1,
            "type": "tilelayer",
            "visible": True,
            "width": width,
            "x": 0,
            "y": 0
        }],
        "nextlayerid": 2,
        "nextobjectid": 1,
        "orientation": "orthogonal",
        "renderorder": "right-down",
        "tiledversion": "1.7.2",
        "tileheight": 16,
        "tilesets": [{"firstgid": 1, "source": "dizzy_tiles.json"}],
        "tilewidth": 16,
        "type": "map",
        "version": "1.6",
        "width": width
    }
    
    with open(filename, 'w') as f:
        json.dump(map_data, f)
    print(f"✓ Created {filename}")

def create_forest_village():
    """Экран 1: Лес и деревня Dizzy"""
    # Используем тайлы из оригинальной карты
    # 109-112: трава/земля, 33-44: земля, 94-96: облака
    
    tiles = [[0] * 40 for _ in range(15)]
    
    # === ЗЕМЛЯ (последние 2 ряда) ===
    for x in range(40):
        tiles[13][x] = 33  # Трава сверху
        tiles[14][x] = 34  # Земля
    
    # === ДЕРЕВЬЯ ===
    # Дерево 1 (x=5)
    tiles[10][5] = 109  # Ствол
    tiles[11][5] = 109  # Ствол
    tiles[12][5] = 109  # Ствол
    tiles[9][4] = 94    # Крона лево
    tiles[9][5] = 95    # Крона центр
    tiles[9][6] = 96    # Крона право
    tiles[10][4] = 94
    tiles[10][6] = 96
    
    # Дерево 2 (x=15)
    tiles[10][15] = 109
    tiles[11][15] = 109
    tiles[12][15] = 109
    tiles[9][14] = 94
    tiles[9][15] = 95
    tiles[9][16] = 96
    tiles[10][14] = 94
    tiles[10][16] = 96
    
    # Дерево 3 (x=28)
    tiles[10][28] = 109
    tiles[11][28] = 109
    tiles[12][28] = 109
    tiles[9][27] = 94
    tiles[9][28] = 95
    tiles[9][29] = 96
    tiles[10][27] = 94
    tiles[10][29] = 96
    
    # === ДОМИК DIZZY (x=20-23) ===
    # Стены
    for y in range(10, 13):
        tiles[y][20] = 177
        tiles[y][21] = 178
        tiles[y][22] = 179
        tiles[y][23] = 180
    # Крыша
    tiles[9][20] = 160
    tiles[9][21] = 161
    tiles[9][22] = 162
    tiles[9][23] = 163
    tiles[8][21] = 140
    tiles[8][22] = 141
    
    # === ОБЛАКА ===
    cloud_spots = [(2, 2), (10, 3), (18, 2), (26, 4), (34, 3)]
    for cx, cy in cloud_spots:
        if cx + 2 < 40:
            tiles[cy][cx] = 1
            tiles[cy][cx+1] = 2
            tiles[cy][cx+2] = 3
    
    # === ХОЛМЫ/КУСТЫ ===
    tiles[12][8] = 109
    tiles[12][9] = 110
    tiles[12][10] = 111
    tiles[11][9] = 94
    
    tiles[12][32] = 109
    tiles[12][33] = 110
    tiles[12][34] = 111
    tiles[11][33] = 94
    
    # Flatten
    flat = []
    for row in tiles:
        flat.extend(row)
    
    create_map("assets/dizzy_map.json", "#87ceeb", flat)

def create_castle():
    """Экран 2: Замок"""
    tiles = [[0] * 40 for _ in range(15)]
    
    # === ПОЛ ЗАМКА ===
    for x in range(40):
        tiles[13][x] = 241  # Каменный пол
        tiles[14][x] = 243  # Каменный пол глубже
    
    # === СТЕНЫ ПО КРАЯМ ===
    for y in range(5, 13):
        tiles[y][0] = 226
        tiles[y][1] = 227
        tiles[y][38] = 228
        tiles[y][39] = 230
    
    # === БАШНИ ===
    # Левая башня (x=8-9)
    for y in range(3, 13):
        tiles[y][8] = 249
        tiles[y][9] = 250
    # Зубцы
    tiles[2][8] = 241
    tiles[2][9] = 243
    tiles[1][8] = 241
    tiles[1][9] = 243
    
    # Правая башня (x=30-31)
    for y in range(3, 13):
        tiles[y][30] = 249
        tiles[y][31] = 250
    # Зубцы
    tiles[2][30] = 241
    tiles[2][31] = 243
    tiles[1][30] = 241
    tiles[1][31] = 243
    
    # === ФАКЕЛЫ ===
    torch_x = [5, 15, 25, 35]
    for tx in torch_x:
        tiles[10][tx] = 305  # Факел
        tiles[9][tx] = 306   # Огонь
    
    # === ОКНА ===
    window_x = [12, 20, 28]
    for wx in window_x:
        tiles[7][wx] = 252
        tiles[7][wx+1] = 253
        tiles[8][wx] = 254
        tiles[8][wx+1] = 255
    
    # === ДЫМ/ОБЛАКА ===
    for cx in range(0, 40, 10):
        tiles[1][cx] = 1
        tiles[1][cx+1] = 2
    
    # === ЦЕПЬ/ПОДЪЕМНЫЙ МОСТ ===
    for y in range(6, 13):
        tiles[y][19] = 291
        tiles[y][20] = 292
    
    flat = []
    for row in tiles:
        flat.extend(row)
    
    create_map("assets/dizzy_map2.json", "#2a1a0a", flat)

def create_sky():
    """Экран 3: Небесные острова"""
    tiles = [[0] * 40 for _ in range(15)]
    
    # === ПЛАВАЮЩИЕ ОСТРОВА ===
    islands = [
        (3, 11, 10),   # x, y, width - большой остров слева
        (16, 9, 8),    # средний остров
        (27, 12, 9),   # большой остров справа
        (35, 10, 5),   # маленький остров
    ]
    
    for ix, iy, iw in islands:
        # Верх острова (трава)
        for x in range(ix, min(ix + iw, 40)):
            tiles[iy][x] = 33
        # Низ острова (земля)
        for y in range(iy+1, min(iy+3, 15)):
            for x in range(ix, min(ix + iw, 40)):
                tiles[y][x] = 34
    
    # === ДЕРЕВЬЯ НА ОСТРОВАХ ===
    # Дерево на первом острове
    tiles[8][7] = 109
    tiles[9][7] = 109
    tiles[10][7] = 109
    tiles[7][6] = 94
    tiles[7][7] = 95
    tiles[7][8] = 96
    
    # Дерево на третьем острове
    tiles[9][31] = 109
    tiles[10][31] = 109
    tiles[11][31] = 109
    tiles[8][30] = 94
    tiles[8][31] = 95
    tiles[8][32] = 96
    
    # === ОБЛАКА (много!) ===
    for cx in range(0, 40, 4):
        cy = 2 + (cx % 4)
        if cy < 15:
            tiles[cy][cx] = 1
            if cx + 1 < 40:
                tiles[cy][cx+1] = 2
            if cx + 2 < 40:
                tiles[cy][cx+2] = 3
    
    # === ПТИЦЫ/ДЕКОР ===
    tiles[5][12] = 341
    tiles[5][13] = 342
    tiles[6][22] = 341
    tiles[6][23] = 342
    
    flat = []
    for row in tiles:
        flat.extend(row)
    
    create_map("assets/dizzy_map3.json", "#87ceeb", flat)

if __name__ == "__main__":
    print("🎨 Generating beautiful maps for Dizzy...")
    print()
    create_forest_village()
    print("  📍 Forest & Village (Screen 1)")
    create_castle()
    print("  🏰 Castle (Screen 2)")
    create_sky()
    print("  ️  Sky Islands (Screen 3)")
    print()
    print("✅ Done! Rebuild the project in CLion.")
