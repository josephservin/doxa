# The earthquake of 19 September 2017: data

Three places hit by the M7.1 earthquake, for `../puebla2017.edoxa`: Jojutla
(Morelos), Atzala (Puebla), and San Andrés and San Pedro Cholula (Puebla).
Downloaded on 23 December 2026. All files are UTF-8, longitudes and latitudes in
WGS84 degrees. `python3 build.py` makes them again (it needs GDAL's `ogr2ogr`);
the CSV files are kept here so that the program runs without a network and
always on the same data.

| File | A row is | Source |
|---|---|---|
| `quake.csv` | the earthquake | USGS, event `us2000ar20` |
| `towns.csv` | a town: INEGI codes, centre, population in 2010 and 2020 | INEGI, *Principales resultados por localidad* (ITER), censuses of 2010 and 2020 |
| `damage.csv` | a structure that looks damaged from a satellite, with the confidence and the date of the image | UNITAR-UNOSAT, `EQ20170919MEX`, through HDX (CC BY-SA); Cholula by IGG-UNAM |
| `hospitals.csv` | a public general hospital open on the day of the earthquake: the four nearest to each town | Secretaría de Salud, CLUES catalogue of November 2026 |
| `closures.csv` | a hospital out of service after the earthquake, with who reported it. Written by hand, not by `build.py` | El Financiero, 21 September 2017 |
| `roads.csv` | the way by road from a town to another town or a hospital, in metres and seconds | OSRM on OpenStreetMap (© OpenStreetMap contributors, ODbL) |

## The norms

`puebla2017.edoxa` plans with two. How much time they allow and what breaking them
costs are assumptions, as are the hours to assess a town and to rescue in it: neither
source gives a number. The program prints what it assumes.

- *Help at once*: "la primera autoridad que tome conocimiento de ésta, deberá
  proceder a la inmediata prestación de ayuda" (Ley General de Protección Civil,
  art. 21, second paragraph; read in the texts of 19 January 2018 and 21 December
  2023, of which the first marks no reform of that paragraph).
- *Assess the whole area first*: "Preliminary survey of the affected areas for the
  purpose of developing the Sectorisation plan [...] and overall plan of action"
  (INSARAG Guidelines, vol. III, annex B20, level 1). A guideline, not a law.

## Survival

The program lets the worth of a rescue fall as survival did among the people trapped
by the earthquake of 1990 in the Philippines: "from 88% on Day 1, to 35% on Day 2, to 9%
on Day 3, to 0% from Day 4 onward" (Supercourse, University of Pittsburgh,
<https://sites.pitt.edu/~super1/lecture/lec13021/032.htm>, which cites a study that we
have not read). Assumed: that each figure is that of the middle of its day, with
straight lines between; and that it holds for the buildings of Morelos and Puebla. The
same lectures say that under collapsed *earthen* buildings, in Turkey and China, less
than half were alive after 2 to 6 hours: where houses were of adobe, the curve used here
may be too hopeful.

## What the data does not say

- **Damage is an estimate from images, not checked on the ground.** Small damage
  cannot be seen from above. The images are of different days: Cholula 20
  September, Atzala 22 September, Jojutla 3 October. Cholula's points are of low
  confidence and come from another team, over an area wider than the two towns:
  the three counts should not be compared as if they were one survey.
- **Nobody trapped, injured or dead is in the data.** Any such number in a
  simulation is an assumption and must be labelled as one.
- **Population** is that of the localities, not of the municipalities. The program
  uses 2010, the last census before the earthquake; 2020 is after it.
- **Hospitals.** The catalogue is of 2026. A hospital is kept if it opened before
  the earthquake and is working today or closed after it. In 2024 many passed to
  IMSS-Bienestar and have two records: the older is kept. Hospitals without a date
  of opening are left out, among them the IMSS hospital San Alejandro in Puebla
  (`PLIMS000224`, closed in 2020). The catalogue has no number of beds, and does
  not say whether the earthquake put a hospital out of service: `closures.csv` has
  the one found so far, the general hospital of Jojutla, evacuated because of its
  damage. The same report says that at least ten hospitals in Morelos were affected,
  without naming them, so others here may have been too. The IMSS hospital in
  Zacatepec was working on 29 September (Quadratín).
- **Roads** are those of today without traffic, not those of that day, when some
  were closed.
- **Aftershocks** are not here: the USGS lists none within 100 km in the month
  after. The catalogue of the SSN (UNAM) may have small ones, but its download
  asks for a CAPTCHA: get it by hand from <http://www2.ssn.unam.mx:8080/catalogo/>.
