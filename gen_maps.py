import json

def create_map(filename, bgcolor, tile_func):
    data = []
    for row in range(15):
        for col in range(40):
            data.append(tile_func(row, col))
    
    map_data = {
        "backgroundcolor": bgcolor,
        "compressionlevel": -1,
        "height": 15,
        "infinite": False,
        "layers": [{
            "data": data,
            "height": 15,
            "id": 1,
            "name": "Main",
            "opacity": 1,
            "type": "tilelayer",
            "visible": True,
            "width": 40,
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
        "width": 40
    }
    
    with open(filename, 'w') as f:
        json.dump(map_data, f)
    print(f'Created {filename}')

# Map 2: Underground Cave
def cave_tiles(row, col):
    if row == 0:
        return 33 + (col % 10)
    elif row == 14:
        if col in [5, 6, 7, 20, 21, 22, 35, 36, 37]:
            return 15
        return 33 + (col % 10)
    elif row in [4, 8, 11]:
        if col in range(5, 12) or col in range(18, 25) or col in range(30, 37):
            return 108 + (col % 4)
    elif row in [6, 9]:
        if col in range(10, 17) or col in range(25, 32):
            return 108 + (col % 4)
    return 0

create_map('assets/dizzy_map2.json', '#2a1a0a', cave_tiles)

# Map 3: Sky Islands
def sky_tiles(row, col):
    if row == 14:
        if col in range(0, 8) or col in range(32, 40):
            return 108 + (col % 4)
    elif row in [3, 6, 9, 12]:
        if col in range(3, 10):
            return 108 + (col % 4)
        elif col in range(15, 22):
            return 108 + (col % 4)
        elif col in range(28, 35):
            return 108 + (col % 4)
    elif row in [5, 8, 11]:
        if col in range(8, 15):
            return 108 + (col % 4)
        elif col in range(20, 27):
            return 108 + (col % 4)
        elif col in range(33, 40):
            return 108 + (col % 4)
    return 0

create_map('assets/dizzy_map3.json', '#87ceeb', sky_tiles)
