"""Recrea los PNG originales de Hera (opcional, fuera de Unreal). Requiere NumPy, SciPy y Pillow."""
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree

SIZE = 512
OUT = Path(__file__).resolve().parents[1] / "Texturas"
rng = np.random.default_rng(4242)
v, u = np.indices((SIZE, SIZE)) / SIZE
tau = 2 * np.pi


def noise(nx, ny=None, x=u, y=v):
    """Ruido periódico de media cero, con interpolación cúbica."""
    ny = ny or nx
    grid = rng.normal(size=(ny, nx))
    return map_coordinates(grid, (ny * y, nx * x), mode="grid-wrap")


def cells(n, warp, jitter=1):
    """Distancia a la semilla y al borde de cada celda de Voronoi sobre un toro."""
    seeds = (np.indices((n, n)).reshape(2, -1).T + rng.random((n*n, 2)) * jitter) / n
    p = np.stack((u + warp * noise(6), v + warp * noise(6)), axis=2)
    d, _ = cKDTree(seeds, boxsize=1).query(p % 1, k=2)
    return n * d[:, :, 0], n * (d[:, :, 1] - d[:, :, 0])


def save(name, *channels):
    # Tres máscaras lineales independientes. 0.5 conserva el color del vértice.
    rgb = np.stack(channels, axis=2)
    rgb += .5 - rgb.mean(axis=(0, 1))
    Image.fromarray(np.rint(rgb.clip(0, 1) * 255).astype('uint8')).save(OUT / f"T_{name}.png")


def ground():
    grain = rng.normal(size=u.shape)
    ripples = np.cos(tau * (12*v + 2*u + .24*noise(4)))
    sand = .09*ripples + .09*grain + .07*noise(26) - .26*(noise(140) > 1.5)
    # Pinceladas cortas en dos direcciones y manchas de hierba más clara.
    grass = .10*noise(8) + .11*noise(35, 136, u, v + u) + .12*noise(120, 26, u - v, v)
    _, edge = cells(7, .018)
    rock = .11*noise(6) + .07*noise(35) + .05*grain - .4*np.exp(-12*edge) + .07*noise(96)
    save("Suelo", sand, grass, rock)


def structures():
    # Nudos rodeados por vetas largas. U sigue el ancho de la tabla.
    knot = np.sin(np.pi*(u-.32))**2 + .35*np.sin(np.pi*(v-.6))**2
    x = u + .027*noise(5, 3) + .005*noise(16, 5) + .11*np.exp(-18*knot)
    wood = .12*noise(46, 4, x) + .07*noise(154, 12, x) - .28*np.cos(tau*16*x)**10
    wood -= .29*np.exp(-100*knot)
    _, crack = cells(5, .012)
    stone = .095*noise(6) + .08*noise(29) + .07*noise(105) - .35*np.exp(-16*crack)
    y = 7*v + .23*noise(3) + .025*noise(36)
    bark = .08*noise(81, 9) + .11*noise(20, 6) + .15*(y % 1) - .35*np.cos(np.pi*y)**16
    save("Objetos", wood, stone, bark)


def fibers():
    x = u + .017*noise(6, 3) + .003*noise(15, 9)
    fur = .12*noise(138, 12, x) + .12*noise(46, 7, x) + .07*noise(205, 31, x)
    a, b = tau*40*u, tau*40*v
    cloth = .13*(np.cos(2*a) + np.cos(2*b)) + .16*np.sin(a)*np.sin(b) + .055*noise(84)
    # El nervio central cae en U=0.5, tanto en las hojas como en las briznas.
    rib = np.abs(u - .5)
    leaf = .23*np.exp(-rib*32) - .13*rib + .10*np.cos(tau*(10*v - 4*rib)) + .05*noise(42, 4)
    save("Fibras", fur, cloth, leaf)


def details():
    d, edge = cells(9, .009, .65)
    shell = .12*np.cos(8*d) - .3*np.exp(-13*edge) + .05*noise(85)
    cookie = .09*noise(24) + .1*noise(115) - .38*(noise(45) > 1.25) + .06*noise(250)
    metal = .13*noise(5, 198) + .055*noise(12, 59) + .06*noise(5)
    save("Detalles", shell, cookie, metal)


def effects():
    _, edge = cells(8, .03)
    lava = .65*np.exp(-6*edge) + .12*noise(5) + .06*noise(24)
    wave = .21*np.cos(tau*(5*u + 3*v + .23*noise(3))) + .09*noise(10)
    d, _ = cells(15, .005)
    sparks = .58*np.exp(-32*d*d) + .11*noise(5)
    save("Luz", lava, wave, sparks)


def water():
    height = noise(6, 10) + .32*noise(13, 30) + .09*noise(40, 62)
    slopes = [np.roll(height, -1, i) - np.roll(height, 1, i) for i in (1, 0)]
    _, edge = cells(16, .025)
    foam = .54*np.exp(-5*edge) + .12*noise(8) + .055*noise(65)
    save("Agua", *(s * (.14/s.std()) for s in slopes), foam)


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    for generate in (ground, structures, fibers, details, effects, water):
        generate()
