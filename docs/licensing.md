# Licensing and release checklist

The HWM14 C++ project's existing `LICENSE` identifies GPL-3.0-only. `COPYING`
contains the full text. The install step places these files, this note and
`THIRD_PARTY_NOTICES.md` under the installation's `share/licenses/hwm14` by
default.

The status of the upstream model and fixtures remains unresolved. Before
publishing, obtain and record the terms for the translation, the three
coefficient files, the original reference output and the two derived CSVs.
Check the source archive separately from the installed package. A regular
Git archive contains `testdata/` even though CMake omits it from installation.

For a deployment, provision the approved coefficients separately and supply
their directory to `Model::load`. Record hashes together with the executable
version and comparison report. See `THIRD_PARTY_NOTICES.md` for the tested set.
