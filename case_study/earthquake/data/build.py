#!/usr/bin/env python3
"""Rebuild the CSV files of this folder from their public sources (see README.md).

    python3 data/build.py        needs ogr2ogr (GDAL) and a network connection

The downloads are kept in ../build/sources; delete that folder to fetch them again.
The program that uses the data (../puebla2017.edoxa) does not need this script.
"""
import csv, json, math, re, subprocess, urllib.request, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = HERE.parent / "build" / "sources"
QUAKE_DAY = "2017-09-19"
INEGI = "https://www.inegi.org.mx/contenidos/programas/ccpv/"
SOURCES = {
    "quake.csv": "https://earthquake.usgs.gov/fdsnws/event/1/query?eventid=us2000ar20&format=csv",
    "unosat.zip": "https://unosat-maps.web.cern.ch/unosat-maps/MX/EQ20170919MEX/EQ20170919MEX_shp.zip",
    "iter17-2010.zip": INEGI + "2010/datosabiertos/iter_17_2010_csv.zip",
    "iter21-2010.zip": INEGI + "2010/datosabiertos/iter_21_2010_csv.zip",
    "iter17-2020.zip": INEGI + "2020/datosabiertos/iter/iter_17_cpv2020_csv.zip",
    "iter21-2020.zip": INEGI + "2020/datosabiertos/iter/iter_21_cpv2020_csv.zip",
    # the Ministry publishes a new catalogue each month, under a new name
    "clues.xlsx": "http://gobi.salud.gob.mx/gobi/catalogos/catalogosmaestros/ESTABLECIMIENTO_SALUD_202611.xlsx",
}
# town: its localities (state, municipality, locality) and the UNOSAT layer.
# UNOSAT assessed the two Cholulas, one urban area, together.
TOWNS = {
    "jojutla": ("Jojutla", [("17", "012", "0001")], "PL20171003_Jojutla_Damage_Sites"),
    "atzala": ("Atzala", [("21", "021", "0001")], "PL20170922_Atzala_Damage_Sites"),
    "cholula": ("San Andrés y San Pedro Cholula", [("21", "119", "0001"), ("21", "140", "0001")],
                "DG_SanAndresCholulaAndPedroCholula_Damage_Sites_UNAM"),
}
# hospitals that take in the injured of any age (so not maternity, children's...)
GENERAL = re.compile(r"HOSPITAL (GENERAL|REGIONAL|RURAL|INTEGRAL|DE TRAUMA)")
NEAREST = 4  # hospitals kept for each town


def fetch(name):
    f = SRC / name
    if not f.exists():
        with urllib.request.urlopen(SOURCES[name], timeout=100) as r:
            data = r.read()
        if name.endswith((".zip", ".xlsx")) and data[:2] != b"PK":
            raise SystemExit(f"{name}: the server did not send the file ({SOURCES[name]})")
        f.write_bytes(data)
    return f


def layer(name):
    """The rows of a layer of the shapefiles, or of a sheet, through GDAL."""
    src = f"/vsizip/{SRC/'unosat.zip'}/{name}.shp" if name != "CLUES" else str(SRC / "clues.xlsx")
    args = ["ogr2ogr", "-f", "CSV", "/vsistdout/", src]
    if name == "CLUES":
        sheets = zipfile.ZipFile(src).read("xl/workbook.xml").decode()
        args.append(re.search(r'name="(CLUES_\d+)"', sheets).group(1))
    else:
        args += ["-lco", "GEOMETRY=AS_XY"]
    lines = subprocess.run(args, check=True, capture_output=True, encoding="utf-8").stdout.splitlines(True)
    if lines[0].startswith("Field1,"):  # GDAL took the names for a row
        lines = lines[1:]
    return list(csv.DictReader(lines))


def census(state, year):
    z = zipfile.ZipFile(SRC / f"iter{state}-{year}.zip")
    name = next(n for n in z.namelist() if "/conjunto_de_datos/" in n and n.endswith(".csv"))
    rows = csv.DictReader(z.read(name).decode("utf-8-sig").splitlines())
    return {(state, r["MUN"], r["LOC"]): r for r in ({k.upper(): v for k, v in r.items()} for r in rows)}


def degrees(s):  # ' 99°10'51.757"" W'
    d, m, sec = map(float, re.findall(r"[\d.]+", s)[:3])
    return (d + m / 60 + sec / 3600) * (-1 if "W" in s else 1)


def km(a, b):
    p, q = math.radians(a[1]), math.radians(b[1])
    h = math.sin((q - p) / 2) ** 2 + math.cos(p) * math.cos(q) * math.sin(math.radians(b[0] - a[0]) / 2) ** 2
    return 12742 * math.asin(math.sqrt(h))


def iso(d):  # 31/07/2008
    return "-".join(reversed(d.split("/"))) if d else ""


def hospitals_of_2017(rows):
    """General public hospitals that were open on the day of the earthquake."""
    found = []
    for r in rows:
        opened, closed = iso(r["FECHA DE INICIO DE OPERACION"]), iso(r["FECHA EFECTIVA DE BAJA"])
        working = r["ESTATUS DE OPERACION"] == "EN OPERACION"
        if (not r["NOMBRE TIPO ESTABLECIMIENTO"].startswith("DE HOSPITALIZACI")
                or r["CLAVE DE LA INSTITUCION"] == "SMP"  # private
                or not GENERAL.match(r["NOMBRE DE TIPOLOGIA"])
                or not opened or opened > QUAKE_DAY       # opened later, or no one says when
                or not (working or closed > QUAKE_DAY)    # already closed, or no one says when
                or not r["LATITUD"]):
            continue
        at = (float(r["LONGITUD"]), float(r["LATITUD"]))
        found.append({"clues": r["CLUES"], "name": " ".join(r["NOMBRE DE LA UNIDAD"].split()),
                      "institution": r["CLAVE DE LA INSTITUCION"], "level": r["CLAVE NIVEL ATENCION"],
                      "opened": opened, "closed": closed, "at": at})
    # A hospital passed on to another institution has two records with one date of
    # opening: keep the one that ended, which is the one of 2017
    found.sort(key=lambda h: h["closed"] or "9999")
    kept = []
    for h in found:
        if not any(k["opened"] == h["opened"] and km(k["at"], h["at"]) < 0.5 for k in kept):
            kept.append(h)
    return kept


def write(name, header, rows):
    with open(HERE / name, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header)
        w.writerows(rows)
    print(f"{name}: {len(rows)} rows")


def main():
    SRC.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(fetch, SOURCES))

    q = next(csv.DictReader(open(SRC / "quake.csv", encoding="utf-8")))
    write("quake.csv", ["id", "time_utc", "lon", "lat", "depth_km", "magnitude", "place"],
          [[q["id"], q["time"], q["longitude"], q["latitude"], q["depth"], q["mag"], q["place"]]])

    pop = {y: census("17", y) | census("21", y) for y in ("2010", "2020")}
    towns, damage, centre = [], [], {}
    for t, (name, locs, lay) in TOWNS.items():
        at = [(degrees(pop["2020"][l]["LONGITUD"]), degrees(pop["2020"][l]["LATITUD"])) for l in locs]
        centre[t] = tuple(sum(c) / len(at) for c in zip(*at))
        people = [sum(int(pop[y][l]["POBTOT"]) for l in locs) for y in ("2010", "2020")]
        towns.append([t, name, " ".join("".join(l) for l in locs), *(f"{c:.6f}" for c in centre[t]), *people])
        for r in layer(lay):
            damage.append([t, f"{float(r['X']):.6f}", f"{float(r['Y']):.6f}",
                           r["Confidence"].lower(), r["SensorDate"].replace("/", "-")])
    write("towns.csv", ["town", "name", "inegi", "lon", "lat", "population_2010", "population_2020"], towns)
    write("damage.csv", ["town", "lon", "lat", "confidence", "image_date"], damage)

    hs = hospitals_of_2017(layer("CLUES"))
    near = {}
    for t in TOWNS:
        for h in sorted(hs, key=lambda h: km(centre[t], h["at"]))[:NEAREST]:
            near[h["clues"]] = h
    write("hospitals.csv", ["clues", "name", "institution", "level", "lon", "lat", "opened", "closed"],
          [[h["clues"], h["name"], h["institution"], h["level"], f"{h['at'][0]:.6f}", f"{h['at'][1]:.6f}",
            h["opened"], h["closed"]] for h in near.values()])

    # by road, from each town to the other towns and to every hospital
    names = list(TOWNS) + list(near)
    points = [centre[t] for t in TOWNS] + [h["at"] for h in near.values()]
    f = SRC / "roads.json"
    if not f.exists():
        url = ("https://router.project-osrm.org/table/v1/driving/" + ";".join(f"{x:.6f},{y:.6f}" for x, y in points)
               + "?annotations=duration,distance&sources=" + ";".join(str(i) for i in range(len(TOWNS))))
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "edoxa-case-study"}), timeout=60) as r:
            f.write_bytes(r.read())
    table = json.loads(f.read_text())
    if len(table["distances"][0]) != len(names):
        raise SystemExit("roads.json is of other places: delete it and run again")
    write("roads.csv", ["from", "to", "metres", "seconds"],
          [[a, b, round(table["distances"][i][j]), round(table["durations"][i][j])]
           for i, a in enumerate(TOWNS) for j, b in enumerate(names) if a != b])


main()
