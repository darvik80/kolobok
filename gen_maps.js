// Генератор карт для Dizzy
const fs = require('fs');

function createMap(filename, background, tiles) {
    const map = {
        backgroundcolor: background,
        compressionlevel: -1,
        height: 15,
        infinite: false,
        layers: [{
            data: tiles,
            height: 15,
            id: 1,
            name: "Main",
            opacity: 1,
            type: "tilelayer",
            visible: true,
            width: 40,
            x: 0,
            y: 0
        }],
        nextlayerid: 2,
        nextobjectid: 1,
        orientation: "orthogonal",
        renderorder: "right-down",
        tiledversion: "1.7.2",
        tileheight: 16,
        tilesets: [{firstgid: 1, source: "dizzy_tiles.json"}],
        tilewidth: 16,
        type: "map",
        version: "1.6",
        width: 40
    };
    fs.writeFileSync(filename, JSON.stringify(map));
    console.log(`Created ${filename}`);
}

// Экран 2: Замок
const castle = new Array(600).fill(0);

// Пол (ряды 13-14)
for (let x = 0; x < 40; x++) {
    castle[13 * 40 + x] = 241;
    castle[14 * 40 + x] = 243;
}

// Левая стена (x=0-1, y=5-12)
for (let y = 5; y < 13; y++) {
    castle[y * 40 + 0] = 226;
    castle[y * 40 + 1] = 227;
}

// Правая стена (x=38-39, y=5-12)
for (let y = 5; y < 13; y++) {
    castle[y * 40 + 38] = 228;
    castle[y * 40 + 39] = 230;
}

// Левая башня (x=8-9, y=3-12)
for (let y = 3; y < 13; y++) {
    castle[y * 40 + 8] = 249;
    castle[y * 40 + 9] = 250;
}
// Зубцы башни
castle[2 * 40 + 8] = 241;
castle[2 * 40 + 9] = 243;
castle[1 * 40 + 8] = 241;
castle[1 * 40 + 9] = 243;

// Правая башня (x=30-31, y=3-12)
for (let y = 3; y < 13; y++) {
    castle[y * 40 + 30] = 249;
    castle[y * 40 + 31] = 250;
}
// Зубцы башни
castle[2 * 40 + 30] = 241;
castle[2 * 40 + 31] = 243;
castle[1 * 40 + 30] = 241;
castle[1 * 40 + 31] = 243;

// Факелы
[5, 15, 25, 35].forEach(x => {
    castle[10 * 40 + x] = 305;
    castle[9 * 40 + x] = 306;
});

// Окна
[12, 20, 28].forEach(x => {
    castle[7 * 40 + x] = 252;
    castle[7 * 40 + x + 1] = 253;
    castle[8 * 40 + x] = 254;
    castle[8 * 40 + x + 1] = 255;
});

// Дым/облака сверху
for (let x = 0; x < 40; x += 10) {
    castle[1 * 40 + x] = 1;
    castle[1 * 40 + x + 1] = 2;
}

// Подъемный мост (цепи)
for (let y = 6; y < 13; y++) {
    castle[y * 40 + 19] = 291;
    castle[y * 40 + 20] = 292;
}

createMap('assets/dizzy_map2.json', '#2a1a0a', castle);

// Экран 3: Небесные острова
const sky = new Array(600).fill(0);

// Плавающие острова
const islands = [
    [3, 11, 10],
    [16, 9, 8],
    [27, 12, 9],
    [35, 10, 5]
];

islands.forEach(([ix, iy, iw]) => {
    for (let x = ix; x < Math.min(ix + iw, 40); x++) {
        sky[iy * 40 + x] = 33;
        for (let y = iy + 1; y < Math.min(iy + 3, 15); y++) {
            sky[y * 40 + x] = 34;
        }
    }
});

// Деревья на островах
// Дерево 1
sky[8 * 40 + 7] = 109;
sky[9 * 40 + 7] = 109;
sky[10 * 40 + 7] = 109;
sky[7 * 40 + 6] = 94;
sky[7 * 40 + 7] = 95;
sky[7 * 40 + 8] = 96;

// Дерево 2
sky[9 * 40 + 31] = 109;
sky[10 * 40 + 31] = 109;
sky[11 * 40 + 31] = 109;
sky[8 * 40 + 30] = 94;
sky[8 * 40 + 31] = 95;
sky[8 * 40 + 32] = 96;

// Облака
for (let x = 0; x < 40; x += 4) {
    let cy = 2 + (x % 4);
    if (cy < 15) {
        sky[cy * 40 + x] = 1;
        if (x + 1 < 40) sky[cy * 40 + x + 1] = 2;
        if (x + 2 < 40) sky[cy * 40 + x + 2] = 3;
    }
}

// Птицы
sky[5 * 40 + 12] = 341;
sky[5 * 40 + 13] = 342;
sky[6 * 40 + 22] = 341;
sky[6 * 40 + 23] = 342;

createMap('assets/dizzy_map3.json', '#87ceeb', sky);

console.log('Done! Rebuild the project.');
