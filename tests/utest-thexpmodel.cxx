#include "thexpmodel.h"
#include "thdataleg.h"
#include "img.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

TEST_CASE("Survex export preserves leg styles")
{
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_NORMAL) == img_STYLE_NORMAL);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_DIVING) == img_STYLE_DIVING);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_CARTESIAN) == img_STYLE_CARTESIAN);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_CYLPOLAR) == img_STYLE_CYLPOLAR);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_NOSURVEY) == img_STYLE_NOSURVEY);

  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_DIMS) == img_STYLE_NORMAL);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_UNKNOWN) == img_STYLE_NORMAL);
}
