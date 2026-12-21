#include "s100/dataset_render_plan.hpp"
#include "s100/date_dependent.hpp"
#include "s100/drawing_instructions.hpp"
#include "s100/sysdb_pick_report.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int g_fail = 0;

#define CHECK(cond)                                                                           \
  do {                                                                                        \
    if (!(cond)) {                                                                            \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                    \
      ++g_fail;                                                                               \
    }                                                                                         \
  } while (0)

s100::CalendarDate D(int y, int m, int d) {
  return s100::CalendarDate{y, m, d};
}

s100::DrawingInstruction make_di(std::uint64_t fid, const std::string& raw_cmd_stream) {
  s100::DrawingInstructions out;
  s100::parse_drawing_instructions(fid, raw_cmd_stream, out, nullptr);
  CHECK(!out.empty());
  return out.empty() ? s100::DrawingInstruction{} : out.back();
}

void test_iso_date_validation() {
  s100::CalendarDate d{};
  CHECK(s100::parse_iso_date("2026-07-15", d) && d == D(2026, 7, 15));
  CHECK(s100::parse_iso_date("2024-02-29", d) && d == D(2024, 2, 29));
  CHECK(s100::parse_iso_date("2000-02-29", d) && d == D(2000, 2, 29));
  CHECK(!s100::parse_iso_date("2026-02-29", d));
  CHECK(!s100::parse_iso_date("1900-02-29", d));
  CHECK(!s100::parse_iso_date("2026-04-31", d));
  CHECK(!s100::parse_iso_date("2026-13-01", d));
  CHECK(!s100::parse_iso_date("2026-00-10", d));
  CHECK(!s100::parse_iso_date("2026-7-15", d));
  CHECK(!s100::parse_iso_date("20260715", d));
  CHECK(!s100::parse_iso_date("not-a-date", d));
}

void test_all_eight_closures() {
  const auto check_closure = [](const char* closure, s100::CalendarDate day, bool expect) {
    const std::string stream =
        std::string("Date:20260501,20260510;TimeValid:") + closure + ";PointInstruction:BOYSPP01";
    const auto di = make_di(1, stream);
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(day)) == expect);
  };

  // closedInterval [May 1, May 10]
  check_closure("closedInterval", D(2026, 4, 30), false);
  check_closure("closedInterval", D(2026, 5, 1), true);
  check_closure("closedInterval", D(2026, 5, 10), true);
  check_closure("closedInterval", D(2026, 5, 11), false);

  // openInterval (May 1, May 10)
  check_closure("openInterval", D(2026, 5, 1), false);
  check_closure("openInterval", D(2026, 5, 2), true);
  check_closure("openInterval", D(2026, 5, 9), true);
  check_closure("openInterval", D(2026, 5, 10), false);

  // geLtInterval [May 1, May 10)
  check_closure("geLtInterval", D(2026, 4, 30), false);
  check_closure("geLtInterval", D(2026, 5, 1), true);
  check_closure("geLtInterval", D(2026, 5, 9), true);
  check_closure("geLtInterval", D(2026, 5, 10), false);

  // gtLeInterval (May 1, May 10]
  check_closure("gtLeInterval", D(2026, 5, 1), false);
  check_closure("gtLeInterval", D(2026, 5, 2), true);
  check_closure("gtLeInterval", D(2026, 5, 10), true);
  check_closure("gtLeInterval", D(2026, 5, 11), false);

  // geSemiInterval [May 1, +inf)
  {
    const auto di = make_di(2, "Date:20260501;TimeValid:geSemiInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 4, 30))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2030, 1, 1))));
  }

  // gtSemiInterval (May 1, +inf)
  {
    const auto di = make_di(3, "Date:20260501;TimeValid:gtSemiInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 2))));
  }

  // leSemiInterval (-inf, May 10]
  {
    const auto di = make_di(4, "Date:,20260510;TimeValid:leSemiInterval;PointInstruction:BOYSPP01");
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2020, 1, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 10))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 11))));
  }

  // ltSemiInterval (-inf, May 10)
  {
    const auto di = make_di(5, "Date:,20260510;TimeValid:ltSemiInterval;PointInstruction:BOYSPP01");
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 9))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 10))));
  }
}

void test_truncated_and_periodic_dates() {
  // ----MMDD & hyphenated --MM-DD
  {
    const auto di = make_di(10, "Date:----0501,----0930;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 4, 30))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2028, 7, 4))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 9, 30))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 10, 1))));
  }
  {
    const auto di = make_di(11, "Date:--05-01,--09-30;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 6, 15))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 1, 15))));
  }

  // Year-wrapping periodic ----1101..----0301
  {
    const auto di = make_di(12, "Date:----1101,----0301;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 10, 31))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 11, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 12, 21))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2027, 1, 15))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2027, 3, 1))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2027, 3, 2))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 15))));
  }

  // Month-only ----MM--
  {
    const auto di = make_di(13, "Date:----06--,----08--;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 31))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 6, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 8, 31))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 9, 1))));
  }

  // YYYYMM-- and YYYY----
  {
    const auto di = make_di(14, "Date:202603--,202604--;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 2, 28))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 3, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 4, 30))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 5, 1))));
  }
  {
    const auto di = make_di(15, "Date:2026----,2026----;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2025, 12, 31))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 1, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 12, 31))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2027, 1, 1))));
  }

  // Day-of-month ------DD
  {
    const auto di = make_di(16, "Date:------10,------15;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 9))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 10))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 15))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 16))));
  }

  // Feb 29 leap vs non-leap handling
  {
    const auto di_only = make_di(17, "Date:----0229,----0229;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(s100::visible_at_viewing_date(di_only, s100::ViewingDateSpec::single(D(2024, 2, 29))));
    CHECK(!s100::visible_at_viewing_date(di_only, s100::ViewingDateSpec::single(D(2026, 2, 28))));
    CHECK(!s100::visible_at_viewing_date(di_only, s100::ViewingDateSpec::single(D(2026, 3, 1))));

    const auto di_end = make_di(18, "Date:----0220,----0229;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(s100::visible_at_viewing_date(di_end, s100::ViewingDateSpec::single(D(2024, 2, 29))));
    CHECK(s100::visible_at_viewing_date(di_end, s100::ViewingDateSpec::single(D(2026, 2, 28))));
    CHECK(!s100::visible_at_viewing_date(di_end, s100::ViewingDateSpec::single(D(2026, 3, 1))));
  }
}

void test_datetime_or_cleartime_and_range_overlap() {
  // DateTime UTC calendar date extraction (with timezone offset crossing midnight)
  {
    // 2026-06-30T23:30:00-02:00 == 2026-07-01T01:30:00Z
    const auto di = make_di(
        20,
        "DateTime:2026-06-30T23:30:00-02:00,2026-07-05T12:00:00Z;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 6, 30))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 5))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::single(D(2026, 7, 6))));
  }

  // Multi-interval OR accumulation & ClearTime reset
  {
    s100::DrawingInstructions out;
    s100::parse_drawing_instructions(
        21,
        "Date:----0301,----0315;TimeValid:closedInterval;"
        "Date:----0901,----0915;TimeValid:closedInterval;"
        "PointInstruction:BOYSPP01;"
        "ClearTime;"
        "PointInstruction:LIGHTS01",
        out, nullptr);
    CHECK(out.size() == 2);
    CHECK(s100::visible_at_viewing_date(out[0], s100::ViewingDateSpec::single(D(2026, 3, 10))));
    CHECK(s100::visible_at_viewing_date(out[0], s100::ViewingDateSpec::single(D(2026, 9, 10))));
    CHECK(!s100::visible_at_viewing_date(out[0], s100::ViewingDateSpec::single(D(2026, 6, 10))));
    // After ClearTime, second instruction has no time_state -> always visible
    CHECK(out[1].time_state.empty());
    CHECK(s100::visible_at_viewing_date(out[1], s100::ViewingDateSpec::single(D(2026, 6, 10))));
  }

  // Viewing date range overlap (range [Apr 1, Nov 1] overlaps fixed [May 10, May 20])
  {
    const auto di = make_di(22, "Date:20260510,20260520;TimeValid:closedInterval;PointInstruction:BOYSPP01");
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::range(D(2026, 4, 1), D(2026, 11, 1))));
    CHECK(s100::visible_at_viewing_date(di, s100::ViewingDateSpec::range(D(2026, 5, 20), D(2026, 6, 1))));
    CHECK(!s100::visible_at_viewing_date(di, s100::ViewingDateSpec::range(D(2026, 5, 21), D(2026, 6, 1))));
  }
}

void test_hud_formatting() {
  const auto ref = D(2026, 12, 21);

  CHECK(!s100::is_date_adjusted(s100::ViewingDateSpec::disabled(), ref));
  CHECK(s100::format_not_real_time_hud(s100::ViewingDateSpec::disabled(), ref).empty());

  CHECK(!s100::is_date_adjusted(s100::ViewingDateSpec::single(ref), ref));
  CHECK(s100::format_not_real_time_hud(s100::ViewingDateSpec::single(ref), ref).empty());

  CHECK(!s100::is_date_adjusted(s100::ViewingDateSpec::range(D(2026, 12, 1), D(2026, 12, 31)), ref));
  CHECK(s100::format_not_real_time_hud(s100::ViewingDateSpec::range(D(2026, 12, 1), D(2026, 12, 31)), ref).empty());

  const auto single_adj = s100::ViewingDateSpec::single(D(2026, 1, 15));
  CHECK(s100::is_date_adjusted(single_adj, ref));
  CHECK(s100::format_not_real_time_hud(single_adj, ref) ==
        "Display Not Real Time \xE2\x80\x93 Display is based on date 15 Jan 2026");

  const auto range_adj = s100::ViewingDateSpec::range(D(2026, 5, 1), D(2026, 9, 30));
  CHECK(s100::is_date_adjusted(range_adj, ref));
  CHECK(s100::format_not_real_time_hud(range_adj, ref) ==
        "Display Not Real Time \xE2\x80\x93 Display is based on viewing date range from 01 May 2026 to 30 Sep 2026");
}

void test_render_plan_and_pick_integration() {
  // Feature 100: summer buoy (May 1 .. Sep 30) + CHDATD01 emitted AFTER ClearTime (edge case!)
  // Feature 200: always-visible lighthouse
  s100::Dataset ds;
  {
    s100::Feature f1;
    f1.id = 100;
    f1.record_id = 100;
    f1.feature_type = "BuoySpecialPurposeGeneral";
    f1.geometry.kind = s100::GeometryKind::Point;
    f1.geometry.point = s100::Point{17.10, 60.80};
    ds.features.push_back(f1);

    s100::Feature f2;
    f2.id = 200;
    f2.record_id = 200;
    f2.feature_type = "BeaconSafeWater";
    f2.geometry.kind = s100::GeometryKind::Point;
    f2.geometry.point = s100::Point{17.10, 60.80};
    ds.features.push_back(f2);
  }

  s100::DrawingInstructions instrs;
  s100::parse_drawing_instructions(
      100,
      "ViewingGroup:27010;DrawingPriority:24;"
      "Date:----0501,----0930;TimeValid:closedInterval;"
      "PointInstruction:BOYSPP01;"
      "ClearTime;"
      "ViewingGroup:27010,90022;DrawingPriority:24;PointInstruction:CHDATD01",
      instrs, nullptr);
  s100::parse_drawing_instructions(
      200,
      "ViewingGroup:27010;DrawingPriority:20;PointInstruction:BCNSAW13",
      instrs, nullptr);
  CHECK(instrs.size() == 3);

  s100::RenderDatasetInput rdi;
  rdi.dataset_key = "S-101:TESTDATE";
  rdi.dataset = &ds;
  rdi.instructions = instrs;

  s100::MaskAssignmentResult empty_masks;

  // 1. Disabled -> all 3 instructions survive
  {
    s100::RenderPlanOptions opts;
    const auto plan = s100::build_chart_render_plan({rdi}, empty_masks, opts);
    CHECK(plan.instructions.size() == 3);
    CHECK(plan.filtered_inactive_count == 0);
  }

  // 2. Winter date (Jan 15) -> Feature 100 main symbol AND its post-ClearTime CHDATD01 BOTH culled!
  {
    s100::RenderPlanOptions opts;
    opts.viewing_date = s100::ViewingDateSpec::single(D(2026, 1, 15));
    const auto plan = s100::build_chart_render_plan({rdi}, empty_masks, opts);
    CHECK(plan.instructions.size() == 1);
    CHECK(plan.instructions[0].instruction.feature_id == 200);
    CHECK(plan.filtered_inactive_count == 2);
  }

  // 3. Summer date (Jul 15) -> Feature 100 + CHDATD01 + Feature 200 all survive
  {
    s100::RenderPlanOptions opts;
    opts.viewing_date = s100::ViewingDateSpec::single(D(2026, 7, 15));
    const auto plan = s100::build_chart_render_plan({rdi}, empty_masks, opts);
    CHECK(plan.instructions.size() == 3);
    CHECK(plan.filtered_inactive_count == 0);
  }

  // 4. compute_sysdb_pick_report integration: winter excludes Feature 100; summer includes both
  {
    s100::SysdbPickEncInput enc_in;
    enc_in.dataset_key = "S-101:TESTDATE";
    enc_in.dataset = &ds;
    enc_in.instructions = &instrs;

    s100::SysdbPickRequest req_winter;
    req_winter.lon = 17.10;
    req_winter.lat = 60.80;
    req_winter.tol_deg = 0.01;
    req_winter.viewing_date = s100::ViewingDateSpec::single(D(2026, 1, 15));
    req_winter.encs.push_back(enc_in);
    const auto rep_winter = s100::compute_sysdb_pick_report(req_winter);
    CHECK(rep_winter.hits.size() == 1);
    if (!rep_winter.hits.empty()) CHECK(rep_winter.hits[0].feature_id == 200);

    s100::SysdbPickRequest req_summer = req_winter;
    req_summer.viewing_date = s100::ViewingDateSpec::single(D(2026, 7, 15));
    const auto rep_summer = s100::compute_sysdb_pick_report(req_summer);
    CHECK(rep_summer.hits.size() == 2);
  }
}

}  // namespace

int run_date_dependent_tests() {
  test_iso_date_validation();
  test_all_eight_closures();
  test_truncated_and_periodic_dates();
  test_datetime_or_cleartime_and_range_overlap();
  test_hud_formatting();
  test_render_plan_and_pick_integration();
  if (g_fail != 0) {
    std::fprintf(stderr, "s100_date_dependent: %d failures\n", g_fail);
    return 1;
  }
  std::printf("s100_date_dependent: OK\n");
  return 0;
}
