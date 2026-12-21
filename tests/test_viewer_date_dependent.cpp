#include "s100/dataset.hpp"
#include "s100/date_dependent.hpp"
#include "s100/feature_catalogue.hpp"
#include "s100/host_adapter.hpp"
#include "s100/iso8211.hpp"
#include "s100/portrayal_catalogue.hpp"
#include "s100/portrayal_engine.hpp"

#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

#define CHECK(cond)                                                                      \
  do {                                                                                   \
    if (!(cond)) {                                                                       \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);               \
      std::exit(1);                                                                      \
    }                                                                                    \
  } while (0)

fs::path src_root() {
  if (const char* env = std::getenv("S100_TESTDATA"); env && *env) {
    fs::path p(env);
    if (p.filename() == "s101") p = p.parent_path();
    if (p.filename() == "testdata") p = p.parent_path();
    return p;
  }
  return fs::path(__FILE__).parent_path().parent_path();
}

std::vector<std::uint8_t> read_bytes(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  CHECK(in.good());
  return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
}

void write_bytes(const fs::path& p, const std::vector<std::uint8_t>& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream out(p, std::ios::binary);
  CHECK(out.good());
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  CHECK(out.good());
}

std::uint16_t rd_u16(const std::uint8_t* p) {
  return static_cast<std::uint16_t>(p[0]) | (static_cast<std::uint16_t>(p[1]) << 8);
}

void wr_u16(std::vector<std::uint8_t>& b, std::uint16_t v) {
  b.push_back(static_cast<std::uint8_t>(v & 0xFF));
  b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}

void append_attr(std::vector<std::uint8_t>& buf,
                 std::uint16_t natc,
                 std::uint16_t atix,
                 std::uint16_t paix,
                 std::uint8_t atin,
                 const std::string& val) {
  wr_u16(buf, natc);
  wr_u16(buf, atix);
  wr_u16(buf, paix);
  buf.push_back(atin);
  buf.insert(buf.end(), val.begin(), val.end());
  buf.push_back(0x1F);
}

std::size_t count_attrs(const std::vector<std::uint8_t>& buf) {
  std::size_t n = 0;
  std::size_t i = 0;
  while (i + 7 <= buf.size()) {
    i += 7;
    while (i < buf.size() && buf[i] != 0x1F) ++i;
    if (i < buf.size()) ++i;
    ++n;
  }
  return n;
}

// Re-encode an ISO/IEC 8211 data record preserving its original 24-byte leader structure
// (updating record length, base address, field lengths, and field positions).
std::vector<std::uint8_t> encode_iso8211_record(const std::uint8_t* orig_leader,
                                                const std::vector<s100::Iso8211Field>& fields) {
  // Determine minimal width for field length & field position (at least 4, up to 9).
  std::size_t total_data = 0;
  std::size_t max_flen = 0;
  for (const auto& f : fields) {
    const std::size_t flen = f.data.size() + 1;  // +1 for field terminator 0x1E
    max_flen = std::max(max_flen, flen);
    total_data += flen;
  }
  const int st = orig_leader[23] - '0';
  int sf = std::max(4, static_cast<int>(std::to_string(max_flen).size()));
  int sp = std::max(4, static_cast<int>(std::to_string(total_data).size()));

  const std::size_t dir_len = fields.size() * static_cast<std::size_t>(st + sf + sp) + 1;
  const std::size_t base_addr = 24 + dir_len;
  const std::size_t rec_len = base_addr + total_data;
  CHECK(rec_len <= 99999);

  std::vector<std::uint8_t> out;
  out.reserve(rec_len);
  out.insert(out.end(), orig_leader, orig_leader + 24);
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%05zu", rec_len);
  std::memcpy(out.data() + 0, buf, 5);
  std::snprintf(buf, sizeof(buf), "%05zu", base_addr);
  std::memcpy(out.data() + 12, buf, 5);
  out[20] = static_cast<std::uint8_t>('0' + sf);
  out[21] = static_cast<std::uint8_t>('0' + sp);

  std::size_t fpos = 0;
  for (const auto& f : fields) {
    CHECK(static_cast<int>(f.tag.size()) == st);
    out.insert(out.end(), f.tag.begin(), f.tag.end());
    const std::size_t flen = f.data.size() + 1;
    std::snprintf(buf, sizeof(buf), "%0*zu", sf, flen);
    out.insert(out.end(), buf, buf + sf);
    std::snprintf(buf, sizeof(buf), "%0*zu", sp, fpos);
    out.insert(out.end(), buf, buf + sp);
    fpos += flen;
  }
  out.push_back(0x1E);  // directory terminator
  for (const auto& f : fields) {
    out.insert(out.end(), f.data.begin(), f.data.end());
    out.push_back(0x1E);  // field terminator
  }
  CHECK(out.size() == rec_len);
  return out;
}

// Build a derived S-101 cell from 101AA00DS0008.000 where prominent features carry
// real S-101 fixedDateRange (20260601..20260831) so the official S-101 PC 2.0.0 Lua rules
// emit real Date/TimeValid instructions + CHDATD01 (VG 90022) highlight symbols.
void build_date_dependent_s101_cell(const fs::path& src_cell, const fs::path& dst_cell) {
  const auto raw = read_bytes(src_cell);
  std::vector<s100::Iso8211Record> recs;
  s100::LoadError err;
  CHECK(s100::parse_iso8211_records(raw, recs, &err));

  std::unordered_map<std::string, std::uint16_t> atcs_by_name;
  std::unordered_map<std::uint16_t, std::string> ftcs_by_code;
  std::uint16_t max_atcs = 0;

  for (const auto& rec : recs) {
    if (auto* atcs = rec.find("ATCS")) {
      std::size_t i = 0;
      while (i < atcs->data.size()) {
        std::size_t u = i;
        while (u < atcs->data.size() && atcs->data[u] != 0x1F) ++u;
        if (u + 3 > atcs->data.size()) break;
        const std::string code(reinterpret_cast<const char*>(atcs->data.data() + i), u - i);
        const std::uint16_t num = rd_u16(atcs->data.data() + u + 1);
        atcs_by_name[code] = num;
        max_atcs = std::max(max_atcs, num);
        i = u + 3;
      }
    }
    if (auto* ftcs = rec.find("FTCS")) {
      std::size_t i = 0;
      while (i < ftcs->data.size()) {
        std::size_t u = i;
        while (u < ftcs->data.size() && ftcs->data[u] != 0x1F) ++u;
        if (u + 3 > ftcs->data.size()) break;
        const std::string code(reinterpret_cast<const char*>(ftcs->data.data() + i), u - i);
        const std::uint16_t num = rd_u16(ftcs->data.data() + u + 1);
        ftcs_by_code[num] = code;
        i = u + 3;
      }
    }
  }

  std::vector<std::pair<std::string, std::uint16_t>> added_atcs;
  auto ensure_atcs = [&](const std::string& name) -> std::uint16_t {
    auto it = atcs_by_name.find(name);
    if (it != atcs_by_name.end()) return it->second;
    const std::uint16_t code = ++max_atcs;
    atcs_by_name[name] = code;
    added_atcs.emplace_back(name, code);
    return code;
  };
  const std::uint16_t kFixedDateRange = ensure_atcs("fixedDateRange");
  const std::uint16_t kDateStart = ensure_atcs("dateStart");
  const std::uint16_t kDateEnd = ensure_atcs("dateEnd");

  const std::set<std::string> target_types = {
      "ShorelineConstruction", "Gate", "Berth", "Pile", "Dam",
      "Crane", "DistanceMark", "FloatingDock", "DockArea", "Dolphin", "Pontoon",
  };

  std::vector<std::uint8_t> out;
  out.reserve(raw.size() + 4096);
  int patched_features = 0;

  for (const auto& rec : recs) {
    if (rec.leader_id == 'L') {
      // Preserve DDR verbatim.
      out.insert(out.end(), raw.begin() + static_cast<std::ptrdiff_t>(rec.offset),
                 raw.begin() + static_cast<std::ptrdiff_t>(rec.offset + rec.length));
      continue;
    }

    bool modified = false;
    auto fields = rec.fields;

    // 1. Append missing ATCS codes to the dataset general info record.
    for (auto& f : fields) {
      if (f.tag == "ATCS" && !added_atcs.empty()) {
        for (const auto& kv : added_atcs) {
          f.data.insert(f.data.end(), kv.first.begin(), kv.first.end());
          f.data.push_back(0x1F);
          wr_u16(f.data, kv.second);
        }
        modified = true;
      }
    }

    // 2. Attach fixedDateRange [20260601, 20260831] to target feature types.
    if (const auto* frid = rec.find("FRID"); frid && frid->data.size() >= 7) {
      const std::uint16_t nftc = rd_u16(frid->data.data() + 5);
      auto it = ftcs_by_code.find(nftc);
      if (it != ftcs_by_code.end() && target_types.count(it->second)) {
        s100::Iso8211Field* attr_f = nullptr;
        for (auto& f : fields) {
          if (f.tag == "ATTR") {
            attr_f = &f;
            break;
          }
        }
        if (!attr_f) {
          fields.push_back(s100::Iso8211Field{"ATTR", {}});
          attr_f = &fields.back();
        }
        const std::uint16_t parent_idx = static_cast<std::uint16_t>(count_attrs(attr_f->data) + 1);
        append_attr(attr_f->data, kFixedDateRange, 1, 0, 1, "");
        append_attr(attr_f->data, kDateStart, 1, parent_idx, 1, "20260601");
        append_attr(attr_f->data, kDateEnd, 1, parent_idx, 1, "20260831");
        modified = true;
        ++patched_features;
      }
    }

    if (!modified) {
      out.insert(out.end(), raw.begin() + static_cast<std::ptrdiff_t>(rec.offset),
                 raw.begin() + static_cast<std::ptrdiff_t>(rec.offset + rec.length));
    } else {
      const auto enc = encode_iso8211_record(raw.data() + rec.offset, fields);
      out.insert(out.end(), enc.begin(), enc.end());
    }
  }

  CHECK(patched_features >= 10);
  write_bytes(dst_cell, out);
}

struct RunResult {
  int exit_code{-1};
  std::string stdout_str;
  std::string stderr_str;
};

RunResult run_viewer(const QString& viewer_exe, const QStringList& args) {
  QProcess proc;
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
  env.insert(QStringLiteral("QT_OPENGL"), QStringLiteral("software"));
  proc.setProcessEnvironment(env);
  proc.start(viewer_exe, args);
  CHECK(proc.waitForStarted(15000));
  CHECK(proc.waitForFinished(60000));
  RunResult r;
  r.exit_code = proc.exitStatus() == QProcess::NormalExit ? proc.exitCode() : -1;
  r.stdout_str = proc.readAllStandardOutput().toStdString();
  r.stderr_str = proc.readAllStandardError().toStdString();
  return r;
}

std::size_t diff_pixels(const QImage& a, const QImage& b, int x0, int y0, int x1, int y1) {
  CHECK(a.size() == b.size());
  const int rx0 = std::max(0, x0);
  const int ry0 = std::max(0, y0);
  const int rx1 = std::min(a.width(), x1);
  const int ry1 = std::min(a.height(), y1);
  std::size_t diff = 0;
  for (int y = ry0; y < ry1; ++y) {
    for (int x = rx0; x < rx1; ++x) {
      if (a.pixel(x, y) != b.pixel(x, y)) ++diff;
    }
  }
  return diff;
}

double avg_luma(const QImage& img, int x0, int y0, int x1, int y1,
                double* min_luma = nullptr, double* max_luma = nullptr) {
  const int rx0 = std::max(0, x0);
  const int ry0 = std::max(0, y0);
  const int rx1 = std::min(img.width(), x1);
  const int ry1 = std::min(img.height(), y1);
  double sum = 0.0;
  double lo = 255.0;
  double hi = 0.0;
  std::size_t n = 0;
  for (int y = ry0; y < ry1; ++y) {
    for (int x = rx0; x < rx1; ++x) {
      const QRgb px = img.pixel(x, y);
      const double l = 0.2126 * qRed(px) + 0.7152 * qGreen(px) + 0.0722 * qBlue(px);
      sum += l;
      lo = std::min(lo, l);
      hi = std::max(hi, l);
      ++n;
    }
  }
  if (min_luma) *min_luma = lo;
  if (max_luma) *max_luma = hi;
  return n > 0 ? (sum / static_cast<double>(n)) : 0.0;
}

}  // namespace

int main(int argc, char** argv) {
  CHECK(argc >= 2);
  const QString viewer_exe = QString::fromLocal8Bit(argv[1]);
  const fs::path root = src_root();

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path work_dir = fs::temp_directory_path() /
                            ("s100_viewer_date_dep_" + std::to_string(stamp));
  fs::create_directories(work_dir);

  // 1. Build derived S-101 cell with real fixedDateRange [20260601, 20260831]
  //    and verify official S-101 PC 2.0.0 Lua rules emit real TimeValid + CHDATD01.
  const fs::path cell_path = work_dir / "101AA00DS0008_dated.000";
  build_date_dependent_s101_cell(root / "testdata/s101/101AA00DS0008.000", cell_path);

  {
    s100::FeatureCatalogue fc;
    CHECK(s100::load_feature_catalogue(
        root / "catalogues/S-101/S-101_FC_2.0.0.xml", fc));
    s100::PortrayalCatalogue pc;
    CHECK(s100::load_portrayal_catalogue(
        root / "catalogues/S-101/PC_2.0.0/portrayal_catalogue.xml", pc));
    s100::Dataset ds;
    CHECK(s100::open_dataset(cell_path, ds));
    s100::S101HostAdapter host(ds, fc);
    s100::PortrayalEngine pe(pc);
    s100::PortrayalContext ctx;
    s100::DrawingInstructions dis;
    CHECK(pe.run(host, ctx, dis));
    int dd_count = 0;
    int hl_count = 0;
    for (const auto& di : dis) {
      if (s100::is_date_dependent_instruction(di)) ++dd_count;
      if (s100::is_date_dependent_highlight_instruction(di)) ++hl_count;
    }
    CHECK(dd_count >= 10);
    CHECK(hl_count >= 10);
  }

  const QString cell_arg = QString::fromStdString(cell_path.string());
  const fs::path p1 = work_dir / "date_realtime.png";
  const fs::path p2 = work_dir / "date_adjusted_hidden.png";
  const fs::path p3 = work_dir / "date_range_highlight.png";
  const fs::path p4 = work_dir / "date_night_palette.png";

  // 2. Render all 4 required scenes offscreen.
  {
    const auto r = run_viewer(viewer_exe, {
        cell_arg,
        QStringLiteral("--view-date"), QStringLiteral("2026-07-15"),
        QStringLiteral("--ref-date"), QStringLiteral("2026-07-15"),
        QStringLiteral("--snapshot"), QString::fromStdString(p1.string()),
    });
    if (r.exit_code != 0) std::fprintf(stderr, "scene1 stderr: %s\n", r.stderr_str.c_str());
    CHECK(r.exit_code == 0);
  }
  {
    const auto r = run_viewer(viewer_exe, {
        cell_arg,
        QStringLiteral("--view-date"), QStringLiteral("2026-01-15"),
        QStringLiteral("--ref-date"), QStringLiteral("2026-07-15"),
        QStringLiteral("--snapshot"), QString::fromStdString(p2.string()),
    });
    if (r.exit_code != 0) std::fprintf(stderr, "scene2 stderr: %s\n", r.stderr_str.c_str());
    CHECK(r.exit_code == 0);
  }
  {
    const auto r = run_viewer(viewer_exe, {
        cell_arg,
        QStringLiteral("--view-date"), QStringLiteral("2026-05-01"),
        QStringLiteral("--view-date-end"), QStringLiteral("2026-06-15"),
        QStringLiteral("--ref-date"), QStringLiteral("2026-07-15"),
        QStringLiteral("--highlight-date-dependent"),
        QStringLiteral("--snapshot"), QString::fromStdString(p3.string()),
    });
    if (r.exit_code != 0) std::fprintf(stderr, "scene3 stderr: %s\n", r.stderr_str.c_str());
    CHECK(r.exit_code == 0);
  }
  {
    const auto r = run_viewer(viewer_exe, {
        cell_arg,
        QStringLiteral("--palette"), QStringLiteral("Night"),
        QStringLiteral("--view-date"), QStringLiteral("2026-01-15"),
        QStringLiteral("--ref-date"), QStringLiteral("2026-07-15"),
        QStringLiteral("--snapshot"), QString::fromStdString(p4.string()),
    });
    if (r.exit_code != 0) std::fprintf(stderr, "scene4 stderr: %s\n", r.stderr_str.c_str());
    CHECK(r.exit_code == 0);
  }

  // 3. Load images and assert strict 1280x800 invariant.
  const QImage img1(QString::fromStdString(p1.string()));
  const QImage img2(QString::fromStdString(p2.string()));
  const QImage img3(QString::fromStdString(p3.string()));
  const QImage img4(QString::fromStdString(p4.string()));
  for (const QImage* im : {&img1, &img2, &img3, &img4}) {
    CHECK(!im->isNull());
    CHECK(im->width() == 1280);
    CHECK(im->height() == 800);
  }

  // 4. Pixel diffs:
  //    - Chart body (y in [120, 760]): Scene 1 vs Scene 2 (culling), Scene 1 vs Scene 3 (CHDATD01),
  //      Scene 2 vs Scene 3 (visible + CHDATD01).
  //    - Top-center HUD band (x in [240, 1040], y in [30, 100]): Scene 1 (no HUD) vs Scene 2 (single HUD),
  //      Scene 2 vs Scene 3 (single-date HUD vs date-range HUD).
  const std::size_t body_1_2 = diff_pixels(img1, img2, 0, 120, 1280, 760);
  const std::size_t body_1_3 = diff_pixels(img1, img3, 0, 120, 1280, 760);
  const std::size_t body_2_3 = diff_pixels(img2, img3, 0, 120, 1280, 760);
  const std::size_t hud_1_2 = diff_pixels(img1, img2, 240, 30, 1040, 100);
  const std::size_t hud_2_3 = diff_pixels(img2, img3, 240, 30, 1040, 100);
  CHECK(body_1_2 > 200);
  CHECK(body_1_3 > 200);
  CHECK(body_2_3 > 200);
  CHECK(hud_1_2 > 500);
  CHECK(hud_2_3 > 200);

  // 5. Night HUD low-luma (< 60) and contrast check (text legible on dark HUD).
  double night_lo = 0.0, night_hi = 0.0;
  const double night_hud_luma = avg_luma(img4, 340, 38, 940, 82, &night_lo, &night_hi);
  CHECK(night_hud_luma < 60.0);
  CHECK((night_hi - night_lo) > 15.0);

  // 6. Export screenshots if S100_VIEWER_DATE_OUT_DIR is set.
  if (const char* out_dir_env = std::getenv("S100_VIEWER_DATE_OUT_DIR");
      out_dir_env && *out_dir_env) {
    const fs::path out_dir(out_dir_env);
    fs::create_directories(out_dir);
    for (const fs::path& src_p : {p1, p2, p3, p4}) {
      fs::copy_file(src_p, out_dir / src_p.filename(), fs::copy_options::overwrite_existing);
    }
  }

  // 7. CLI validation negative tests: must exit with code 2 and non-empty stderr.
  const std::vector<QStringList> bad_invocations = {
      {cell_arg, QStringLiteral("--view-date"), QStringLiteral("2026-02-30")},
      {cell_arg, QStringLiteral("--view-date-end"), QStringLiteral("2026-08-01")},
      {cell_arg, QStringLiteral("--view-date"), QStringLiteral("2026-08-01"),
                 QStringLiteral("--view-date-end"), QStringLiteral("2026-07-01")},
      {cell_arg, QStringLiteral("--highlight-date-dependent"),
                 QStringLiteral("--no-highlight-date-dependent")},
      {cell_arg, QStringLiteral("--ref-date"), QStringLiteral("not-a-date")},
  };
  for (const auto& args : bad_invocations) {
    const auto r = run_viewer(viewer_exe, args);
    CHECK(r.exit_code == 2);
    CHECK(!r.stderr_str.empty());
  }

  std::error_code ec;
  fs::remove_all(work_dir, ec);
  std::printf("viewer_date_dependent PASS (body12=%zu body13=%zu hud12=%zu hud23=%zu night_luma=%.1f)\n",
              body_1_2, body_1_3, hud_1_2, hud_2_3, night_hud_luma);
  return 0;
}
