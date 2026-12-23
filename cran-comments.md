# PROJ 0.8.0

* Fixes a segfault in `proj_crs_text()` when PROJ cannot create the object.

* Fixes the NOTE about native routine registration (`forceSymbols`) on
  r-devel-linux-x86_64-fedora-clang.

* Restores the `--with-data-copy` / `PROJ_GDAL_DATA_COPY` configure support, so
  that macOS binaries include 'proj.db'.

* The minimum PROJ library version is now 8.2.0, declared in SystemRequirements
  and checked in configure.

## Reverse dependencies

Checked reproj, tissot, bigcurve and crstools against PROJ 0.7.0 and 0.8.0, with
no new problems.
