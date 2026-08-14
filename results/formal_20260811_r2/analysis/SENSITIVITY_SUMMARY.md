# One-factor CPU erosion sensitivity

> Generated from deterministic Release `sensitivity_*.csv` rows. Each non-baseline case changes exactly one parameter while terrain, seeds, workload, timestep, and all other erosion parameters remain fixed.

| Case | n | Eroded | Deposited | Outflow | Height SD | Elapsed median (ms) | Max relative mass error | Terrain hash |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| baseline | 10 | 802.583 | 567.001 | 145.243 | 3.49883 | 18.1934 | 3.940e-09 | `8a7cccc1707f826f` |
| capacity=3 | 10 | 398.289 | 257.085 | 82.1052 | 3.50466 | 19.5968 | 7.689e-10 | `0043be6789939fb1` |
| capacity=9 | 10 | 1077.77 | 810.37 | 181.856 | 3.49803 | 16.3174 | 9.364e-11 | `063e393feb3bbd92` |
| erosion=0.25 | 10 | 728.262 | 481.978 | 151.357 | 3.49826 | 23.7306 | 2.040e-09 | `0648efd4f5baeefe` |
| erosion=0.85 | 10 | 848.487 | 618.06 | 143.599 | 3.49889 | 18.2628 | 2.038e-09 | `5d0893acf5d45c54` |
| deposition=0.02 | 10 | 716.792 | 442.25 | 178.173 | 3.49911 | 16.3629 | 3.505e-09 | `34aea394dd2902aa` |
| deposition=0.2 | 10 | 885.532 | 653.51 | 142.304 | 3.49873 | 22.8415 | 9.710e-10 | `e3e94b3a6f58cde1` |
| evaporation=0.002 | 10 | 1211.35 | 885.976 | 252.829 | 3.50001 | 18.0771 | 7.914e-10 | `48a2836be1e72a05` |
| evaporation=0.05 | 10 | 362.166 | 314.74 | 24.8964 | 3.50976 | 8.0023 | 2.965e-10 | `06365566c44928c5` |
| radius=0.5 | 10 | 811.358 | 600.958 | 135.745 | 3.50096 | 14.5169 | 4.276e-10 | `7e604d2e410aadd0` |
| radius=2 | 10 | 731.873 | 439.265 | 172.351 | 3.49371 | 38.0076 | 3.229e-09 | `716e79b926a14a6b` |

## Relative-to-baseline effects

| Case | Eroded / baseline | Deposited / baseline | Outflow / baseline | Height SD / baseline |
|---|---:|---:|---:|---:|
| baseline | 1.000x | 1.000x | 1.000x | 1.000x |
| capacity=3 | 0.496x | 0.453x | 0.565x | 1.002x |
| capacity=9 | 1.343x | 1.429x | 1.252x | 1.000x |
| erosion=0.25 | 0.907x | 0.850x | 1.042x | 1.000x |
| erosion=0.85 | 1.057x | 1.090x | 0.989x | 1.000x |
| deposition=0.02 | 0.893x | 0.780x | 1.227x | 1.000x |
| deposition=0.2 | 1.103x | 1.153x | 0.980x | 1.000x |
| evaporation=0.002 | 1.509x | 1.563x | 1.741x | 1.000x |
| evaporation=0.05 | 0.451x | 0.555x | 0.171x | 1.003x |
| radius=0.5 | 1.011x | 1.060x | 0.935x | 1.001x |
| radius=2 | 0.912x | 0.775x | 1.187x | 0.999x |

The experiment establishes parameter sensitivity for this procedural input and workload; it does not calibrate parameters to real soil or rainfall. Direction and effect size should be interpreted from the table rather than assumed from a parameter's name. Identical hashes across repetitions show within-executable repeatability for each case.
