#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <proj.h>
#include <math.h>
#include <stdio.h>

// Column names for the output matrix matching PJ_FACTORS struct fields
static const char* PJ_FACTORS_NAMES[] = {
    "meridional_scale",
    "parallel_scale",
    "areal_scale",
    "angular_distortion",
    "meridian_parallel_angle",
    "meridian_convergence",
    "tissot_semimajor",
    "tissot_semiminor",
    "dx_dlam",
    "dx_dphi",
    "dy_dlam",
    "dy_dphi"
};

#define N_FACTORS 12

// C_proj_factors(crs, lp)
// crs: character(1) - a PROJ CRS definition string
// lp: numeric matrix with 2 columns (longitude, latitude in degrees)
// returns: numeric matrix with N_FACTORS columns, nrow = nrow(lp)
SEXP C_proj_factors(SEXP crs_, SEXP lp_) {
    PJ_CONTEXT* ctx = proj_context_create();
    if (ctx == NULL) {
        Rf_error("Failed to create PROJ context");
    }

    const char* crs_str = Rf_translateCharUTF8(STRING_ELT(crs_, 0));
    PJ* pj = proj_create(ctx, crs_str);
    if (pj == NULL) {
        int err = proj_context_errno(ctx);
        const char* msg = proj_context_errno_string(ctx, err);
        // copy before destroying the context that may own the string
        char buf[512];
        if (proj_context_get_database_path(ctx) == NULL) {
            snprintf(buf, sizeof(buf), "%s (no usable proj.db found by the PROJ library, see proj_data_info())",
                     msg ? msg : "unknown PROJ error");
        } else {
            snprintf(buf, sizeof(buf), "%s", msg ? msg : "unknown PROJ error");
        }
        proj_context_destroy(ctx);
        Rf_error("%s", buf);
    }

    R_xlen_t n = Rf_nrows(lp_);
    const double* lp = REAL_RO(lp_);
    R_xlen_t n_fail = 0;
    int first_err = 0;

    SEXP out = PROTECT(Rf_allocMatrix(REALSXP, (int)n, N_FACTORS));
    double* out_ptr = REAL(out);

    for (R_xlen_t i = 0; i < n; i++) {
        double lon_deg = lp[i];          // column 1: longitude
        double lat_deg = lp[i + n];      // column 2: latitude
        PJ_COORD coord = proj_coord(
            lon_deg * M_PI / 180.0,
            lat_deg * M_PI / 180.0,
            0.0, 0.0
        );
        proj_errno_reset(pj);
        PJ_FACTORS f = proj_factors(pj, coord);
        if (proj_errno(pj) != 0) {
            if (n_fail == 0) first_err = proj_errno(pj);
            n_fail++;
            for (int j = 0; j < N_FACTORS; j++) out_ptr[i + n * j] = R_NaN;
            proj_errno_reset(pj);
            continue;
        }

        out_ptr[i + n * 0]  = f.meridional_scale;
        out_ptr[i + n * 1]  = f.parallel_scale;
        out_ptr[i + n * 2]  = f.areal_scale;
        out_ptr[i + n * 3]  = f.angular_distortion;
        out_ptr[i + n * 4]  = f.meridian_parallel_angle;
        out_ptr[i + n * 5]  = f.meridian_convergence;
        out_ptr[i + n * 6]  = f.tissot_semimajor;
        out_ptr[i + n * 7]  = f.tissot_semiminor;
        out_ptr[i + n * 8]  = f.dx_dlam;
        out_ptr[i + n * 9]  = f.dx_dphi;
        out_ptr[i + n * 10] = f.dy_dlam;
        out_ptr[i + n * 11] = f.dy_dphi;
    }

    // set column names
    SEXP dimnames = PROTECT(Rf_allocVector(VECSXP, 2));
    SEXP colnames = PROTECT(Rf_allocVector(STRSXP, N_FACTORS));
    for (int j = 0; j < N_FACTORS; j++) {
        SET_STRING_ELT(colnames, j, Rf_mkChar(PJ_FACTORS_NAMES[j]));
    }
    SET_VECTOR_ELT(dimnames, 0, R_NilValue);
    SET_VECTOR_ELT(dimnames, 1, colnames);
    Rf_setAttrib(out, R_DimNamesSymbol, dimnames);

    // A row can legitimately fail (e.g. a pole for a cylindrical projection)
    // and that is NaN by design, but if *every* row fails the problem is the
    // setup, not the coordinates: typically no usable proj.db, which
    // proj_factors() reports per-row through errno rather than failing
    // proj_create(). Surface that once rather than returning silent NaN.
    char fail_msg[512];
    int all_failed = n > 0 && n_fail == n;
    if (all_failed) {
        const char* emsg = proj_context_errno_string(ctx, first_err);
        const char* hint = proj_context_get_database_path(ctx) == NULL
            ? " (no usable proj.db found by the PROJ library, see proj_data_info())" : "";
        // copy before destroying the context that may own the string
        snprintf(fail_msg, sizeof(fail_msg), "%s%s", emsg ? emsg : "unknown PROJ error", hint);
    }

    // destroy before warning: with options(warn = 2) Rf_warning() does not return
    proj_destroy(pj);
    proj_context_destroy(ctx);

    // Rf_warning() can allocate: keep out protected until it returns
    if (all_failed) {
        Rf_warning("proj_factors() failed for all %lld coordinates: %s",
                   (long long) n, fail_msg);
    }

    UNPROTECT(3);
    return out;
}
