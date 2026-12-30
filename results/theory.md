# The theory against the simulation

Written by theory/check.py. Games are followed from the moment the last lot is sold, unless it says otherwise.

## Salary thresholds

The bank pays a player who leaves jail at once 0.2056 x salary - $6.52 a turn, and one who sits there 0.1908 x salary - $5.68.

With every group split up, a player who owns nothing breaks even at a salary of $119; with three railroads in one hand and both utilities in another, at $173. With one group in one hand, fully built, and the rest split:

| group | gain a turn at $200, owning nothing | breaks even at a salary of |
|---|---|---|
| brown | -0.5 | $203 |
| light blue | -26.5 | $339 |
| pink | -50.0 | $462 |
| orange | -76.3 | $600 |
| red | -84.1 | $641 |
| yellow | -84.1 | $641 |
| green | -94.6 | $696 |
| dark blue | -75.8 | $597 |
| railroads | -8.9 | $243 |
| utilities | +14.2 | $131 |

Two players with one street group each, the other lots shared out in turn, both gain at $200 for 14 of the 28 pairs of groups: brown and light blue, light blue and pink, pink and orange, pink and dark blue, orange and red, orange and yellow, orange and green, orange and dark blue, red and yellow, red and green, red and dark blue, yellow and green, yellow and dark blue, green and dark blue.


## Mean gains

With the lots dealt out at random and cash no object, what each player gained over 60,000 rounds against the exact mean. 1888 players: mean error $0.16 a turn, standard deviation $2.24; the sign agrees for 100.0%.


## Forecasts

| setting | games | drawn | expected, averages only | expected, reduced game | right, averages only | right, reduced game |
|---|---|---|---|---|---|---|
| no trading, 2 players | 728 | 22.9% | 41.6% | 23.9% | 81.0% | 97.5% |
| no trading, 3 players | 1188 | 49.5% | 55.1% | 50.4% | 95.1% | 97.1% |
| no trading, 4 players | 1307 | 69.7% | 72.8% | 70.1% | 97.6% | 98.2% |
| no trading, 5 players | 1365 | 78.4% | 79.7% | 78.0% | 98.8% | 98.6% |
| no trading, 6 players | 1382 | 83.9% | 85.2% | 84.0% | 99.1% | 99.2% |
| no trading, 7 players | 1389 | 86.8% | 87.6% | 86.5% | 99.4% | 99.6% |
| no trading, 8 players | 1392 | 91.3% | 91.3% | 90.7% | 99.7% | 99.6% |
| simple swaps, 2 players | 372 | 0.0% | 15.7% | 0.1% | 89.8% | 100.0% |
| simple swaps, 3 players | 713 | 1.1% | 9.0% | 1.5% | 95.1% | 99.9% |
| simple swaps, 4 players | 1095 | 16.9% | 24.9% | 17.8% | 96.5% | 99.0% |
| simple swaps, 5 players | 1272 | 39.9% | 45.8% | 40.9% | 97.8% | 98.5% |
| simple swaps, 6 players | 1326 | 57.6% | 61.2% | 58.3% | 98.7% | 99.2% |
| simple swaps, 7 players | 1370 | 69.7% | 72.6% | 70.1% | 99.0% | 99.5% |
| simple swaps, 8 players | 1383 | 80.7% | 82.0% | 80.7% | 99.4% | 99.6% |
| no trading, 4 players, $50 salary | 1341 | 0.5% | 5.7% | 1.8% | 95.6% | 98.8% |
| no trading, 4 players, $75 salary | 1328 | 19.1% | 34.0% | 26.0% | 83.3% | 85.8% |
| no trading, 4 players, $100 salary | 1325 | 40.2% | 48.9% | 42.7% | 90.6% | 93.2% |
| no trading, 4 players, $150 salary | 1320 | 60.3% | 64.9% | 59.8% | 94.3% | 95.9% |
| no trading, 4 players, $600 salary | 1369 | 76.2% | 88.3% | 76.8% | 88.5% | 96.7% |
| no trading, 8 players, $50 salary | 1398 | 1.6% | 2.9% | 1.6% | 98.1% | 98.4% |
| no trading, 8 players, $75 salary | 1398 | 32.4% | 39.8% | 31.8% | 78.5% | 80.9% |
| no trading, 8 players, $100 salary | 1396 | 66.3% | 71.1% | 66.9% | 88.3% | 88.5% |
| no trading, 8 players, $150 salary | 1395 | 85.9% | 86.8% | 84.8% | 96.9% | 96.9% |
| no trading, 8 players, $600 salary | 1397 | 91.8% | 98.2% | 92.0% | 93.7% | 99.6% |
| no trading, 2 players, wealth x 4 | 728 | 27.6% | 41.6% | 29.4% | 85.4% | 96.7% |
| no trading, 2 players, wealth x 16 | 728 | 37.8% | 41.6% | 36.7% | 95.6% | 97.7% |
| no trading, 4 players, wealth x 4 | 1307 | 72.0% | 72.7% | 71.9% | 98.9% | 99.1% |
| no trading, 4 players, wealth x 16 | 1307 | 72.4% | 72.7% | 72.5% | 99.1% | 99.0% |
| no trading, 8 players, wealth x 4 | 1392 | 91.3% | 91.3% | 91.2% | 99.9% | 99.9% |
| no trading, 8 players, wealth x 16 | 1392 | 91.4% | 91.4% | 91.3% | 99.7% | 99.9% |
| real trading, 4 players, from round 30 | 71 | 26.8% | 38.0% | 26.0% | 91.5% | 98.6% |
| real trading, 6 players, from round 30 | 129 | 63.6% | 66.9% | 63.3% | 93.8% | 94.6% |
| real trading, 8 players, from round 30 | 146 | 74.7% | 78.4% | 76.5% | 95.9% | 95.2% |


## Who goes broke, and who inherits

| no trading | bankruptcies | were losing money on average | heir charged most / other / bank, % | expected, % | draws where all gain at the end |
|---|---|---|---|---|---|
| 4 players, $200 | 2500 | 92.9% | 94 / 4 / 2 | 86 / 7 / 7 | 100.0% |
| 8 players, $200 | 1999 | 95.1% | 91 / 6 / 3 | 85 / 8 / 7 | 100.0% |
| 4 players, $200, wealth x 16 | 2341 | 99.5% | 93 / 5 / 2 | 86 / 8 / 6 | 100.0% |
| 4 players, $100 | 4292 | 85.9% | 79 / 9 / 12 | 76 / 11 / 13 | 100.0% |
| 4 players, $75 | 5325 | 82.4% | 71 / 12 / 17 | 71 / 13 / 16 | 99.6% |
| 8 players, $75 | 8297 | 90.0% | 48 / 27 / 24 | 47 / 28 / 25 | 97.5% |


## Draws with and without groups, no trading

| players | games | drawn | nobody has a group | same, lots dealt out evenly | same, each lot at random | drawn if nobody has | drawn if somebody has | no group, and no two can swap into one | nor any three |
|---|---|---|---|---|---|---|---|---|---|
| 2 | 2975 | 24.7% | 13.9% | 6.8% | 4.3% | 95.9% | 13.2% | 0.0% | 0.0% |
| 3 | 5110 | 49.5% | 37.0% | 28.2% | 21.9% | 98.3% | 20.8% | 0.2% | 0.0% |
| 4 | 5649 | 67.4% | 55.5% | 46.4% | 38.1% | 99.0% | 27.9% | 9.0% | 0.0% |
| 5 | 5838 | 77.5% | 65.7% | 59.8% | 50.1% | 99.5% | 35.4% | 28.9% | 2.7% |
| 6 | 5920 | 83.6% | 73.6% | 68.1% | 59.0% | 99.7% | 38.7% | 49.5% | 21.4% |
| 7 | 5968 | 86.9% | 78.3% | 75.0% | 65.3% | 99.9% | 40.4% | 62.3% | 41.2% |
| 8 | 5978 | 89.6% | 81.1% | 78.5% | 69.5% | 99.9% | 45.3% | 70.5% | 57.4% |


## Draws from the way lots are claimed

| players | drawn, lots dealt at random | drawn, first to land | drawn, full simulation, all games | same, games that sell every lot | no group, first to land | every lot sold and no group, full simulation, all games |
|---|---|---|---|---|---|---|
| 2 | 9.4% | 13.7% | 13.0% | 25.9% | 7.0% | 7.1% |
| 3 | 30.6% | 44.2% | 41.9% | 50.1% | 32.2% | 31.1% |
| 4 | 49.4% | 60.9% | 64.0% | 68.1% | 48.5% | 52.0% |
| 5 | 61.5% | 76.3% | 75.4% | 77.4% | 65.2% | 63.7% |
| 6 | 69.8% | 82.2% | 82.0% | 83.0% | 71.9% | 72.6% |
| 7 | 74.5% | 86.8% | 86.7% | 87.3% | 77.8% | 77.3% |
| 8 | 79.5% | 88.4% | 89.9% | 90.2% | 81.1% | 81.8% |


## Trading from the same positions

| players | games | expected without trading | expected with trading, reduced game | drawn with trading, full simulation | deals a game, reduced game |
|---|---|---|---|---|---|
| 2 | 140 | 31% | 31% | 29% | 0.00 |
| 3 | 140 | 50% | 2% | 1% | 1.38 |
| 4 | 140 | 68% | 21% | 17% | 0.86 |
| 5 | 140 | 80% | 54% | 55% | 0.46 |
| 6 | 140 | 81% | 64% | 61% | 0.24 |
| 7 | 140 | 87% | 78% | 74% | 0.12 |
| 8 | 140 | 89% | 81% | 81% | 0.15 |
