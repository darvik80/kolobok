import json

# Map 2: Underground Cave
data = []
width = 40
height = 15

for row in range(height):
    for col in range(width):
        if row == 0:
            # Ceiling
            data.append(33 + (col % 10))
        elif row == 14:
            # Floor with damage tiles
            if col in [5, 6, 7, 20, 21, 22, 35, 36, 37]:
                data.append(15)
            else:
                data.append(33 + (col % 10))
        elif row in [4, 8, 11]:
            # Platforms
            if col in range(5, 12) or col in range(18, 25) or col in range(30, 37):
                data.append(108 + (col % 4))
            else:
                data.append(0)
        elif row in [6, 9]:
            # More platforms
            if col in range(10, 17) or col in range(25, 32):
                data.append(108 + (col % 4))
            else:
                data.append(0)
        else:
            data.append(0)

map2 = {
    "backgroundcolor": "#2a1a0a",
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

with open('assets/dizzy_map2.json', 'w') as f:
    json.dump(map2, f, indent=1)

print("Map 2 created")

# Map 3: Sky Islands
data3 = []
for row in range(height):
    for col in range(width):
        if row == 14:
            if col in range(0, 8) or col in range(32, 40):
                data3.append(108 + (col % 4))
            else:
                data3.append(0)
        elif row in [3, 6, 9, 12]:
            if col in range(3, 10):
                data3.append(108 + (col % 4))
            elif col in range(15, 22):
                data3.append(108 + (col % 4))
            elif col in range(28, 35):
                data3.append(108 + (col % 4))
            else:
                data3.append(0)
        elif row in [5, 8, 11]:
            if col in range(8, 15):
                data3.append(108 + (col % 4))
            elif col in range(20, 27):
                data3.append(108 + (col % 4))
            elif col in range(33, 40):
                data3.append(108 + (col % 4))
            else:
                data3.append(0)
        else:
            data3.append(0)

map3 = {
    "backgroundcolor": "#87ceeb",
    "compressionlevel": -1,
    "height": 15,
    "infinite": False,
    "layers": [{
        "data": data3,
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

with open('assets/dizzy_map3.json', 'w') as f:
    json.dump(map3, f, indent=1)

print("Map 3 created")
