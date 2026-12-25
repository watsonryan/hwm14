# Model and data provenance

The C++ library implements the Horizontal Wind Model 2014, release HWM14.123114
(31 December 2014), and the associated disturbance wind and quasi-dipole
calculations. The model distribution identifies Douglas P. Drob and John
Emmert, Space Science Division, Naval Research Laboratory, as contacts.

The reference checkout used here is `FORT_HWM14` revision
`54b6243b622cba115299e1fbcaa1e1d3dec795b1`. Its `README.txt` describes
the model, files and references, including the following work.

- Drob et al. (2015), *An Update to the Horizontal Wind Model (HWM)*
- [Drob et al. (2008), HWM07](https://doi.org/10.1029/2008JA013668)
- [Emmert et al. (2008), DWM07](https://doi.org/10.1029/2008JA013541)

## Fixture inventory

The first three files in `testdata/` below match the checkout's top-level
coefficient files byte for byte. The fourth matches its `test/gfortran.txt`.
The last two are derivatives produced by `tools/convert_gfortran_to_csv.py`.
The converter and the comparison harness are local development tools.

| File | Purpose | SHA-256 |
|---|---|---|
| hwm123114.bin | Quiet wind | `6e445f8337c7efc815b7ff7f9f967d8a9a16b469d93df9c46e54930553beb906` |
| dwm07b104i.dat | Disturbance wind | `f2b8eff002d55b0f6d49d202c73b7a9cb6685f2c6bb57f1291a2adc7aa07cf4f` |
| gd2qd.dat | Quasi-dipole transformation | `6bb1f2384e30b409240ee92c32726ed2a3d73eb550c05e0969d1178032319804` |
| gfortran.txt | Reference output | `2b1d4f4f103be3531393c48bf32d034548babfb6c080549884cad9fd3a2c8652` |
| golden_profiles.csv | Geographic profiles | `54d57e7d2bfb4d6c65e3208d5d3c1cb1d9e0b6f701b7150f286b4107956b73f3` |
| golden_dwm07b.csv | Magnetic profiles | `6909b13f06aa1d4611bc28330de5fe9a90535d20a4e938d4f0a32346316e97b6` |

## Distribution status

The reference checkout's `fpm.toml` lists its license as `?`. This inventory
records provenance only. Confirm terms for the port, data and reference
outputs before publishing a distribution. The installed CMake package omits
the fixtures and the independent Fortran implementation. The optional combined
test uses a separately provided NRLMSIS 2.1 installation and parameter file.
