#include "s100/conceptual_schema.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace s100 {

namespace {

std::string trim(std::string_view s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return std::string(s.substr(b, e - b));
}

std::string to_lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  return out;
}

bool is_ascii_alpha(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool is_ascii_digit(char c) {
  return (c >= '0' && c <= '9');
}

bool is_ascii_alnum(char c) {
  return is_ascii_alpha(c) || is_ascii_digit(c);
}

bool is_ascii_hex(char c) {
  return is_ascii_digit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

bool is_leap_year(int y) {
  return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m, bool has_year) {
  static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 0;
  if (m == 2) return (!has_year || is_leap_year(y)) ? 29 : 28;
  return kDays[m - 1];
}

bool parse_uint_fixed(std::string_view s, int* out) {
  if (s.empty()) return false;
  int v = 0;
  for (char c : s) {
    if (!is_ascii_digit(c)) return false;
    v = v * 10 + (c - '0');
  }
  *out = v;
  return true;
}

bool parse_iso_date(std::string_view s, bool* out_extended) {
  int y = 0, m = 0, d = 0;
  if (s.size() == 8) {
    if (!parse_uint_fixed(s.substr(0, 4), &y) ||
        !parse_uint_fixed(s.substr(4, 2), &m) ||
        !parse_uint_fixed(s.substr(6, 2), &d)) {
      return false;
    }
    if (out_extended) *out_extended = false;
  } else if (s.size() == 10 && s[4] == '-' && s[7] == '-') {
    if (!parse_uint_fixed(s.substr(0, 4), &y) ||
        !parse_uint_fixed(s.substr(5, 2), &m) ||
        !parse_uint_fixed(s.substr(8, 2), &d)) {
      return false;
    }
    if (out_extended) *out_extended = true;
  } else {
    return false;
  }
  if (m < 1 || m > 12) return false;
  const int maxd = days_in_month(y, m, true);
  return d >= 1 && d <= maxd;
}

bool parse_iso_time(std::string_view s, bool* out_extended) {
  int hh = 0, mm = 0, ss = 0;
  std::size_t pos = 0;
  bool ext = false;
  if (s.size() >= 8 && s[2] == ':' && s[5] == ':') {
    ext = true;
    if (!parse_uint_fixed(s.substr(0, 2), &hh) ||
        !parse_uint_fixed(s.substr(3, 2), &mm) ||
        !parse_uint_fixed(s.substr(6, 2), &ss)) {
      return false;
    }
    pos = 8;
  } else if (s.size() >= 6) {
    ext = false;
    if (!parse_uint_fixed(s.substr(0, 2), &hh) ||
        !parse_uint_fixed(s.substr(2, 2), &mm) ||
        !parse_uint_fixed(s.substr(4, 2), &ss)) {
      return false;
    }
    pos = 6;
  } else {
    return false;
  }
  if (hh < 0 || hh > 23 || mm < 0 || mm > 59 || ss < 0 || ss > 59) return false;
  if (pos < s.size() && (s[pos] == '.' || s[pos] == ',')) {
    ++pos;
    std::size_t frac = 0;
    while (pos < s.size() && is_ascii_digit(s[pos])) { ++pos; ++frac; }
    if (frac == 0) return false;
  }
  if (pos < s.size()) {
    if (s[pos] == 'Z' || s[pos] == 'z') {
      ++pos;
      if (pos != s.size()) return false;
    } else if (s[pos] == '+' || s[pos] == '-') {
      ++pos;
      int th = 0, tm = 0;
      const std::string_view tz = s.substr(pos);
      if (ext) {
        if (tz.size() != 5 || tz[2] != ':' ||
            !parse_uint_fixed(tz.substr(0, 2), &th) ||
            !parse_uint_fixed(tz.substr(3, 2), &tm)) {
          return false;
        }
      } else {
        if (tz.size() != 4 ||
            !parse_uint_fixed(tz.substr(0, 2), &th) ||
            !parse_uint_fixed(tz.substr(2, 2), &tm)) {
          return false;
        }
      }
      if (th < 0 || th > 23 || tm < 0 || tm > 59) return false;
    } else {
      return false;
    }
  }
  if (out_extended) *out_extended = ext;
  return true;
}

bool parse_truncated_date(std::string_view s) {
  // 8-char S-100 form: YYYYMMDD with '-' for omitted parts
  if (s.size() == 8) {
    const std::string_view ys = s.substr(0, 4);
    const std::string_view ms = s.substr(4, 2);
    const std::string_view ds = s.substr(6, 2);
    const bool has_y = (ys != "----");
    const bool has_m = (ms != "--");
    const bool has_d = (ds != "--");
    if (!has_y && !has_m && !has_d) return false;
    int y = 0, m = 0, d = 0;
    if (has_y && !parse_uint_fixed(ys, &y)) return false;
    if (has_m && !parse_uint_fixed(ms, &m)) return false;
    if (has_d && !parse_uint_fixed(ds, &d)) return false;
    if (has_m && (m < 1 || m > 12)) return false;
    if (has_d) {
      const int maxd = has_m ? days_in_month(y, m, has_y) : 31;
      if (d < 1 || d > maxd) return false;
    }
    return true;
  }
  // XML truncated forms: --MM, YYYY, --MM-DD, YYYY-MM, ---DD
  if (s.size() == 4 && s[0] == '-' && s[1] == '-') {
    int m = 0;
    return parse_uint_fixed(s.substr(2, 2), &m) && m >= 1 && m <= 12;
  }
  if (s.size() == 4) {
    int y = 0;
    return parse_uint_fixed(s, &y);
  }
  if (s.size() == 7 && s[0] == '-' && s[1] == '-' && s[4] == '-') {
    int m = 0, d = 0;
    if (!parse_uint_fixed(s.substr(2, 2), &m) || !parse_uint_fixed(s.substr(5, 2), &d)) return false;
    return m >= 1 && m <= 12 && d >= 1 && d <= days_in_month(0, m, false);
  }
  if (s.size() == 7 && s[4] == '-') {
    int y = 0, m = 0;
    return parse_uint_fixed(s.substr(0, 4), &y) &&
           parse_uint_fixed(s.substr(5, 2), &m) && m >= 1 && m <= 12;
  }
  if (s.size() == 5 && s.substr(0, 3) == "---") {
    int d = 0;
    return parse_uint_fixed(s.substr(3, 2), &d) && d >= 1 && d <= 31;
  }
  return false;
}

bool has_no_ws_or_ctrl(std::string_view s) {
  for (unsigned char c : s) {
    if (c <= 0x20 || c >= 0x7F) return false;
  }
  return true;
}

bool parse_bool(std::string_view raw, bool* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "true" || s == "1" || s == "yes") { *out = true; return true; }
  if (s == "false" || s == "0" || s == "no") { *out = false; return true; }
  return false;
}

bool parse_int(std::string_view raw, int* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end != s.c_str() + s.size()) return false;
  *out = static_cast<int>(v);
  return true;
}

bool parse_double(std::string_view raw, double* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size() || !std::isfinite(v)) return false;
  *out = v;
  return true;
}

std::vector<std::string> split_trimmed(std::string_view s, char delim) {
  std::vector<std::string> out;
  std::size_t pos = 0;
  while (pos <= s.size()) {
    const std::size_t next = s.find(delim, pos);
    const std::string item = trim(next == std::string_view::npos
                                      ? s.substr(pos)
                                      : s.substr(pos, next - pos));
    if (!item.empty()) out.push_back(item);
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  return out;
}

bool parse_multiplicity(std::string_view raw, CslMultiplicity* out) {
  const std::string s = trim(raw);
  if (s.empty()) return false;
  const std::size_t dots = s.find("..");
  if (dots == std::string::npos) {
    if (s == "*") {
      out->lower = 0;
      out->infinite_upper = true;
      out->upper = 0;
      return true;
    }
    int v = 0;
    if (!parse_int(s, &v)) return false;
    out->lower = v;
    out->infinite_upper = false;
    out->upper = v;
    return true;
  }
  int lo = 0;
  if (!parse_int(std::string_view(s).substr(0, dots), &lo)) return false;
  const std::string hi_s = trim(std::string_view(s).substr(dots + 2));
  out->lower = lo;
  if (hi_s == "*") {
    out->infinite_upper = true;
    out->upper = 0;
    return true;
  }
  int hi = 0;
  if (!parse_int(hi_s, &hi)) return false;
  out->infinite_upper = false;
  out->upper = hi;
  return true;
}

bool is_valid_multiplicity(const CslMultiplicity& m) {
  if (m.lower < 0) return false;
  if (!m.infinite_upper && m.upper < m.lower) return false;
  return true;
}

bool parse_interval_type(std::string_view raw, CslIntervalType* out) {
  const std::string s = to_lower_ascii(trim(raw));
  if (s == "openinterval" || s == "open_interval") { *out = CslIntervalType::OpenInterval; return true; }
  if (s == "geltinterval" || s == "ge_lt_interval") { *out = CslIntervalType::GeLtInterval; return true; }
  if (s == "gtleinterval" || s == "gt_le_interval") { *out = CslIntervalType::GtLeInterval; return true; }
  if (s == "closedinterval" || s == "closed_interval") { *out = CslIntervalType::ClosedInterval; return true; }
  if (s == "gtsemiinterval" || s == "gt_semi_interval") { *out = CslIntervalType::GtSemiInterval; return true; }
  if (s == "gesemiinterval" || s == "ge_semi_interval") { *out = CslIntervalType::GeSemiInterval; return true; }
  if (s == "ltsemiinterval" || s == "lt_semi_interval") { *out = CslIntervalType::LtSemiInterval; return true; }
  if (s == "lesemiinterval" || s == "le_semi_interval") { *out = CslIntervalType::LeSemiInterval; return true; }
  return false;
}

bool needs_lower(CslIntervalType c) {
  return c != CslIntervalType::LtSemiInterval && c != CslIntervalType::LeSemiInterval;
}

bool needs_upper(CslIntervalType c) {
  return c != CslIntervalType::GtSemiInterval && c != CslIntervalType::GeSemiInterval;
}

bool is_valid_range(const CslNumericRange& r) {
  if (needs_lower(r.closure) && !r.has_lower) return false;
  if (needs_upper(r.closure) && !r.has_upper) return false;
  if (r.has_lower && !std::isfinite(r.lower)) return false;
  if (r.has_upper && !std::isfinite(r.upper)) return false;
  if (needs_lower(r.closure) && needs_upper(r.closure)) {
    if (r.lower > r.upper) return false;
    if (r.lower == r.upper && r.closure != CslIntervalType::ClosedInterval) return false;
  }
  return true;
}

bool is_valid_instant(const CslTmInstant& inst) {
  const bool hd = !trim(inst.date).empty();
  const bool ht = !trim(inst.time).empty();
  const bool hdt = !trim(inst.date_time).empty();
  if (!hd && !ht && !hdt) return false;
  if (hd && !validate_csl_primitive(CslPrimitiveType::TruncatedDate, inst.date)) return false;
  if (ht && !validate_csl_primitive(CslPrimitiveType::Time, inst.time)) return false;
  if (hdt && !validate_csl_primitive(CslPrimitiveType::DateTime, inst.date_time)) return false;
  return true;
}

void add_diag(ConceptualSchemaReport* rep,
              const std::string& code,
              CslIssueSeverity sev,
              const std::string& clause,
              const std::string& subject,
              const std::string& detail) {
  rep->diagnostics.push_back(CslDiagnostic{code, sev, clause, subject, detail});
  if (sev == CslIssueSeverity::Invalid) ++rep->invalid_issue_count;
  else ++rep->warning_issue_count;
}

} // namespace

bool validate_csl_primitive(CslPrimitiveType type,
                            std::string_view value,
                            std::string* reason) {
  auto fail = [&](const std::string& msg) -> bool {
    if (reason) *reason = msg;
    return false;
  };
  switch (type) {
    case CslPrimitiveType::Integer:
    case CslPrimitiveType::PositiveInteger:
    case CslPrimitiveType::NonNegativeInteger: {
      if (value.empty()) return fail("empty integer literal");
      std::size_t i = 0;
      if (value[0] == '+' || value[0] == '-') i = 1;
      if (i >= value.size()) return fail("sign without digits");
      for (; i < value.size(); ++i) {
        if (!is_ascii_digit(value[i])) return fail("non-digit in integer");
      }
      char* end = nullptr;
      const std::string tmp(value);
      const long long v = std::strtoll(tmp.c_str(), &end, 10);
      if (end != tmp.c_str() + tmp.size()) return fail("invalid integer");
      if (type == CslPrimitiveType::PositiveInteger && v <= 0) return fail("must be > 0");
      if (type == CslPrimitiveType::NonNegativeInteger && v < 0) return fail("must be >= 0");
      return true;
    }
    case CslPrimitiveType::Real: {
      if (value.empty() || !has_no_ws_or_ctrl(value)) return fail("invalid real literal");
      double v = 0.0;
      if (!parse_double(value, &v)) return fail("non-finite or malformed real");
      return true;
    }
    case CslPrimitiveType::Boolean:
      if (value == "true" || value == "false") return true;
      return fail("Boolean must be strictly 'true' or 'false'");
    case CslPrimitiveType::CharacterString:
      return true;
    case CslPrimitiveType::Date:
      if (parse_iso_date(value, nullptr)) return true;
      return fail("invalid ISO 8601 Date");
    case CslPrimitiveType::Time:
      if (parse_iso_time(value, nullptr)) return true;
      return fail("invalid ISO 8601 Time");
    case CslPrimitiveType::DateTime: {
      const std::size_t tpos = value.find('T');
      if (tpos == std::string_view::npos) return fail("missing 'T' separator in DateTime");
      bool dext = false, text = false;
      if (!parse_iso_date(value.substr(0, tpos), &dext)) return fail("invalid date part in DateTime");
      if (!parse_iso_time(value.substr(tpos + 1), &text)) return fail("invalid time part in DateTime");
      if (dext != text) return fail("mixed basic and extended ISO 8601 formats in DateTime");
      return true;
    }
    case CslPrimitiveType::TruncatedDate:
      if (parse_truncated_date(value)) return true;
      return fail("invalid S100_TruncatedDate");
  }
  return fail("unknown primitive type");
}

bool resolve_support_file_uri(std::string_view file_uri,
                              std::string* out_relative_path) {
  if (!has_no_ws_or_ctrl(file_uri)) return false;
  const std::string low = to_lower_ascii(file_uri);
  std::string_view rest;
  if (low.rfind("file:///", 0) == 0) {
    rest = file_uri.substr(8);
  } else if (low.rfind("file:/", 0) == 0) {
    rest = file_uri.substr(6);
  } else {
    return false;
  }
  if (rest.empty() || rest.front() == '/' || rest.find('\\') != std::string_view::npos) {
    return false;
  }
  // Reject any ".." segment
  std::size_t pos = 0;
  while (pos <= rest.size()) {
    const std::size_t next = rest.find('/', pos);
    const std::string_view seg = (next == std::string_view::npos)
                                     ? rest.substr(pos)
                                     : rest.substr(pos, next - pos);
    if (seg.empty() || seg == "." || seg == "..") return false;
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  if (out_relative_path) *out_relative_path = "SUPPORT_FILES/" + std::string(rest);
  return true;
}

bool validate_csl_derived(CslDerivedType type,
                          std::string_view value,
                          std::string* reason) {
  auto fail = [&](const std::string& msg) -> bool {
    if (reason) *reason = msg;
    return false;
  };
  if (value.empty() || !has_no_ws_or_ctrl(value)) return fail("empty or contains whitespace/control");
  switch (type) {
    case CslDerivedType::Uri: {
      const std::size_t col = value.find(':');
      if (col == std::string_view::npos || col == 0 || col + 1 >= value.size()) {
        return fail("URI requires scheme:hier-part");
      }
      if (!is_ascii_alpha(value[0])) return fail("URI scheme must start with letter");
      for (std::size_t i = 1; i < col; ++i) {
        const char c = value[i];
        if (!is_ascii_alnum(c) && c != '+' && c != '-' && c != '.') {
          return fail("invalid character in URI scheme");
        }
      }
      return true;
    }
    case CslDerivedType::Url: {
      const std::string low = to_lower_ascii(value);
      if ((low.rfind("http://", 0) == 0 && low.size() > 7) ||
          (low.rfind("https://", 0) == 0 && low.size() > 8) ||
          (low.rfind("ftp://", 0) == 0 && low.size() > 6) ||
          (low.rfind("file:/", 0) == 0 && low.size() > 6)) {
        return true;
      }
      return fail("URL must use http://, https://, ftp://, or file:/");
    }
    case CslDerivedType::Urn: {
      const std::string low = to_lower_ascii(value);
      if (low.rfind("urn:", 0) != 0) return fail("URN must start with urn:");
      const std::string_view rest = value.substr(4);
      const std::size_t col = rest.find(':');
      if (col == std::string_view::npos || col == 0 || col > 32 || col + 1 >= rest.size()) {
        return fail("URN requires urn:<NID>:<NSS>");
      }
      const std::string_view nid = rest.substr(0, col);
      if (nid.front() == '-' || nid.back() == '-') return fail("URN NID cannot start/end with '-'");
      for (char c : nid) {
        if (!is_ascii_alnum(c) && c != '-') return fail("invalid char in URN NID");
      }
      const std::string_view nss = rest.substr(col + 1);
      for (std::size_t i = 0; i < nss.size(); ++i) {
        const char c = nss[i];
        if (c == '%') {
          if (i + 2 >= nss.size() || !is_ascii_hex(nss[i + 1]) || !is_ascii_hex(nss[i + 2])) {
            return fail("malformed percent-encoding in URN NSS");
          }
          i += 2;
        }
      }
      return true;
    }
    case CslDerivedType::SupportFileUri: {
      std::string rel;
      if (resolve_support_file_uri(value, &rel)) return true;
      return fail("invalid RFC 8089 support file URI");
    }
  }
  return fail("unknown derived type");
}

bool interval_contains(const CslNumericRange& range, double x) {
  if (!std::isfinite(x) || !is_valid_range(range)) return false;
  switch (range.closure) {
    case CslIntervalType::OpenInterval:   return x > range.lower && x < range.upper;
    case CslIntervalType::GeLtInterval:   return x >= range.lower && x < range.upper;
    case CslIntervalType::GtLeInterval:   return x > range.lower && x <= range.upper;
    case CslIntervalType::ClosedInterval: return x >= range.lower && x <= range.upper;
    case CslIntervalType::GtSemiInterval: return x > range.lower;
    case CslIntervalType::GeSemiInterval: return x >= range.lower;
    case CslIntervalType::LtSemiInterval: return x < range.upper;
    case CslIntervalType::LeSemiInterval: return x <= range.upper;
  }
  return false;
}

ConceptualSchemaReport evaluate_conceptual_schema(const ConceptualSchemaSpec& spec) {
  ConceptualSchemaReport rep;
  rep.package_name = spec.package_name;
  rep.version = spec.version;
  rep.sample_count = spec.value_samples.size();
  rep.range_count = spec.ranges.size();
  rep.measure_count = spec.measures.size();
  rep.temporal_count = spec.indeterminate_dates.size() + spec.instants.size() + spec.periods.size();
  rep.class_count = spec.classes.size();
  rep.association_count = spec.associations.size();

  if (trim(spec.package_name).empty()) {
    add_diag(&rep, "MissingPackageIdentity", CslIssueSeverity::Invalid, "1-4.3",
             "schema", "package_name is required");
  }

  for (const auto& vs : spec.value_samples) {
    std::string why;
    if (!vs.is_derived) {
      if (!validate_csl_primitive(vs.primitive_type, vs.literal, &why)) {
        add_diag(&rep, "InvalidPrimitiveLiteral", CslIssueSeverity::Invalid, "1-4.5.2",
                 "sample:" + vs.id, why);
      }
    } else {
      if (!validate_csl_derived(vs.derived_type, vs.literal, &why)) {
        add_diag(&rep, "InvalidDerivedLiteral", CslIssueSeverity::Invalid, "1-4.6",
                 "sample:" + vs.id, why);
      }
    }
  }

  for (const auto& r : spec.ranges) {
    if (!is_valid_range(r)) {
      add_diag(&rep, "InvalidNumericRange", CslIssueSeverity::Invalid, "1-4.5.3.4",
               "range:" + r.id, "numeric range bounds incompatible with S100_IntervalType closure");
    }
  }

  for (const auto& m : spec.measures) {
    if (!std::isfinite(m.value) || trim(m.uom.name).empty()) {
      add_diag(&rep, "InvalidMeasure", CslIssueSeverity::Invalid, "1-4.5.3.6",
               "measure:" + m.id, "Measure requires finite value and non-empty UnitOfMeasure name");
    }
  }

  for (const auto& idate : spec.indeterminate_dates) {
    if ((idate.position != CslIndeterminatePosition::Before &&
         idate.position != CslIndeterminatePosition::After) ||
        !validate_csl_primitive(CslPrimitiveType::TruncatedDate, idate.value)) {
      add_diag(&rep, "InvalidIndeterminateDate", CslIssueSeverity::Invalid, "1-4.5.3.8",
               "indeterminate_date:" + idate.id,
               "S100_IndeterminateDate requires Before/After and valid TruncatedDate");
    }
  }

  for (const auto& inst : spec.instants) {
    if (!is_valid_instant(inst)) {
      add_diag(&rep, "InvalidTmInstant", CslIssueSeverity::Invalid, "1-4.5.3.9",
               "instant:" + inst.id, "S100_TM_Instant requires at least one valid date/time/dateTime");
    }
  }

  for (const auto& per : spec.periods) {
    bool ok = true;
    if (needs_lower(per.closure) && (!per.has_begin || !is_valid_instant(per.begin))) ok = false;
    if (needs_upper(per.closure) && (!per.has_end || !is_valid_instant(per.end))) ok = false;
    if (per.has_begin && !is_valid_instant(per.begin)) ok = false;
    if (per.has_end && !is_valid_instant(per.end)) ok = false;
    if (ok && per.has_begin && per.has_end &&
        per.begin.date == per.end.date &&
        per.begin.time == per.end.time &&
        per.begin.date_time == per.end.date_time &&
        per.closure != CslIntervalType::ClosedInterval) {
      ok = false;
    }
    if (!ok) {
      add_diag(&rep, "InvalidTmPeriod", CslIssueSeverity::Invalid, "1-4.5.3.10",
               "period:" + per.id, "S100_TM_Period endpoints incompatible with closure or invalid");
    }
  }

  std::unordered_map<std::string, const CslClassDef*> cls_map;
  for (const auto& c : spec.classes) {
    if (!c.name.empty()) cls_map[c.name] = &c;
  }

  for (const auto& c : spec.classes) {
    const std::string csubj = "class:" + c.name;
    if (c.has_operations) {
      add_diag(&rep, "ClassHasOperations", CslIssueSeverity::Warning, "1-4.3",
               csubj, "S-100 UML Profile classes normally do not declare operations");
    }
    if (c.super_classes.size() > 1) {
      add_diag(&rep, "MultipleInheritanceWarning", CslIssueSeverity::Warning, "1-4.3",
               csubj, "multiple inheritance discouraged in S-100 UML Profile");
    }

    // Collect inherited non-derived attribute names
    std::unordered_set<std::string> inherited_attrs;
    std::unordered_set<std::string> visited_cls;
    std::vector<std::string> stack = c.super_classes;
    visited_cls.insert(c.name);
    while (!stack.empty()) {
      const std::string cur = stack.back();
      stack.pop_back();
      if (!visited_cls.insert(cur).second) continue;
      auto it = cls_map.find(cur);
      if (it == cls_map.end()) continue;
      for (const auto& a : it->second->attributes) {
        if (!a.is_derived && !a.name.empty()) inherited_attrs.insert(a.name);
      }
      for (const auto& sc : it->second->super_classes) stack.push_back(sc);
    }

    std::unordered_set<std::string> local_attrs;
    for (const auto& a : c.attributes) {
      const std::string asubj = "attribute:" + c.name + "." + a.name;
      if (trim(a.type_name).empty()) {
        add_diag(&rep, "MissingAttributeType", CslIssueSeverity::Invalid, "1-4.4",
                 asubj, "attribute must declare an explicit type (no default type)");
      }
      if (a.visibility == CslVisibility::Protected || a.visibility == CslVisibility::Private) {
        add_diag(&rep, "NonPublicAttributeWarning", CslIssueSeverity::Warning, "1-4.4",
                 asubj, "S-100 UML Profile attributes should be public ('+')");
      }
      if (!a.is_derived && !a.name.empty()) {
        if (!local_attrs.insert(a.name).second || inherited_attrs.count(a.name) > 0) {
          add_diag(&rep, "DuplicateAttributeName", CslIssueSeverity::Invalid, "1-4.4",
                   asubj, "duplicate non-derived attribute name in class/superclass context");
        }
      }
      if (a.is_read_only && trim(a.initial_value).empty()) {
        add_diag(&rep, "ReadOnlyMissingInitialValue", CslIssueSeverity::Invalid, "1-4.4",
                 asubj, "readOnly attribute requires an initial value");
      }
      if (!is_valid_multiplicity(a.multiplicity)) {
        add_diag(&rep, "InvalidMultiplicity", CslIssueSeverity::Invalid, "1-4.5.3.2",
                 asubj, "multiplicity lower < 0 or upper < lower");
      }
      if (a.is_ordered && !a.multiplicity.infinite_upper && a.multiplicity.upper <= 1) {
        add_diag(&rep, "OrderedMultiplicityInvalid", CslIssueSeverity::Invalid, "1-4.4",
                 asubj, "{ordered} requires upper multiplicity > 1");
      }
    }

    if (c.stereotype == CslStereotype::Enumeration) {
      std::unordered_set<std::string> lits;
      bool ok = !c.literals.empty();
      for (const auto& l : c.literals) {
        if (trim(l).empty() || !lits.insert(l).second) { ok = false; break; }
      }
      if (!ok) {
        add_diag(&rep, "InvalidEnumerationLiterals", CslIssueSeverity::Invalid, "1-4.7",
                 csubj, "<<Enumeration>> requires >= 1 unique non-empty literal");
      }
    } else if (c.stereotype == CslStereotype::Codelist) {
      bool ok = true;
      if (c.codelist_type == CslCodelistType::Unspecified) {
        ok = false;
      } else if (c.codelist_type == CslCodelistType::OpenEnumeration) {
        std::unordered_set<std::string> lits;
        if (c.literals.empty()) ok = false;
        for (const auto& l : c.literals) {
          if (trim(l).empty() || !lits.insert(l).second) { ok = false; break; }
        }
      } else {
        const bool uri_ok = validate_csl_derived(CslDerivedType::Url, c.codelist_uri) ||
                            validate_csl_derived(CslDerivedType::Urn, c.codelist_uri);
        if (!c.literals.empty() || !uri_ok) ok = false;
      }
      if (!ok) {
        add_diag(&rep, "InvalidCodelistProfile", CslIssueSeverity::Invalid, "1-4.8",
                 csubj, "<<Codelist>> violates OpenEnumeration/Dictionary literal or URI rule");
      }
    }
  }

  for (const auto& as : spec.associations) {
    const std::string subj = "association:" + as.name;
    bool profile_ok = as.ends.size() >= 2;
    bool any_role = false;
    for (const auto& e : as.ends) {
      if (!is_valid_multiplicity(e.multiplicity)) {
        add_diag(&rep, "InvalidMultiplicity", CslIssueSeverity::Invalid, "1-4.9",
                 subj, "association end multiplicity is invalid");
      }
      if (!trim(e.role_name).empty()) any_role = true;
      if (as.kind == CslAssociationKind::Composition && e.is_container) {
        if (e.multiplicity.infinite_upper || e.multiplicity.upper > 1) {
          profile_ok = false;
        }
      }
    }
    if (!any_role && (trim(as.name).empty() || !as.has_direction)) {
      profile_ok = false;
    }
    if (!profile_ok) {
      add_diag(&rep, "InvalidAssociationProfile", CslIssueSeverity::Invalid, "1-4.9",
               subj, "association violates ends, naming/direction, or composition container bound");
    }
    if (as.ends.size() > 2) {
      add_diag(&rep, "NaryAssociationWarning", CslIssueSeverity::Warning, "1-4.9",
               subj, "N-ary association (>2 ends) discouraged in S-100 UML Profile");
    }
  }

  if (rep.invalid_issue_count > 0) rep.verdict = CslVerdict::Invalid;
  else if (rep.warning_issue_count > 0) rep.verdict = CslVerdict::Warning;
  else rep.verdict = CslVerdict::Valid;
  return rep;
}

bool parse_conceptual_schema_ini(std::string_view text,
                                 ConceptualSchemaSpec* out,
                                 std::string* error) {
  if (!out) return false;
  ConceptualSchemaSpec spec;

  enum class SecKind {
    None,
    Schema,
    Sample,
    Range,
    Measure,
    IndeterminateDate,
    Instant,
    Period,
    Class,
    Attribute,
    Association
  };

  SecKind sec = SecKind::None;
  std::size_t idx = 0;
  std::size_t attr_cls_idx = 0;
  std::size_t attr_idx = 0;
  std::unordered_map<std::string, std::size_t> class_idx_by_name;

  std::istringstream iss{std::string(text)};
  std::string line;
  int line_no = 0;
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = "line " + std::to_string(line_no) + ": " + msg;
    return false;
  };

  while (std::getline(iss, line)) {
    ++line_no;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';') continue;

    if (t.front() == '[' && t.back() == ']') {
      const std::string hdr = trim(std::string_view(t).substr(1, t.size() - 2));
      if (hdr == "schema") {
        sec = SecKind::Schema;
      } else if (hdr.rfind("sample.", 0) == 0 && hdr.size() > 7) {
        CslValueSample vs;
        vs.id = hdr.substr(7);
        spec.value_samples.push_back(std::move(vs));
        sec = SecKind::Sample;
        idx = spec.value_samples.size() - 1;
      } else if (hdr.rfind("range.", 0) == 0 && hdr.size() > 6) {
        CslNumericRange r;
        r.id = hdr.substr(6);
        spec.ranges.push_back(std::move(r));
        sec = SecKind::Range;
        idx = spec.ranges.size() - 1;
      } else if (hdr.rfind("measure.", 0) == 0 && hdr.size() > 8) {
        CslMeasure m;
        m.id = hdr.substr(8);
        m.kind = "Measure";
        spec.measures.push_back(std::move(m));
        sec = SecKind::Measure;
        idx = spec.measures.size() - 1;
      } else if (hdr.rfind("indeterminate_date.", 0) == 0 && hdr.size() > 19) {
        CslIndeterminateDate id;
        id.id = hdr.substr(19);
        spec.indeterminate_dates.push_back(std::move(id));
        sec = SecKind::IndeterminateDate;
        idx = spec.indeterminate_dates.size() - 1;
      } else if (hdr.rfind("instant.", 0) == 0 && hdr.size() > 8) {
        CslTmInstant inst;
        inst.id = hdr.substr(8);
        spec.instants.push_back(std::move(inst));
        sec = SecKind::Instant;
        idx = spec.instants.size() - 1;
      } else if (hdr.rfind("period.", 0) == 0 && hdr.size() > 7) {
        CslTmPeriod per;
        per.id = hdr.substr(7);
        spec.periods.push_back(std::move(per));
        sec = SecKind::Period;
        idx = spec.periods.size() - 1;
      } else if (hdr.rfind("class.", 0) == 0 && hdr.size() > 6) {
        CslClassDef c;
        c.name = hdr.substr(6);
        spec.classes.push_back(std::move(c));
        sec = SecKind::Class;
        idx = spec.classes.size() - 1;
        class_idx_by_name[spec.classes[idx].name] = idx;
      } else if (hdr.rfind("attribute.", 0) == 0 && hdr.size() > 10) {
        const std::string rest = hdr.substr(10);
        const std::size_t dot = rest.find('.');
        if (dot == std::string::npos || dot == 0 || dot + 1 >= rest.size()) {
          return fail("expected [attribute.<class>.<name>]");
        }
        const std::string cname = rest.substr(0, dot);
        const std::string aname = rest.substr(dot + 1);
        auto cit = class_idx_by_name.find(cname);
        if (cit == class_idx_by_name.end()) {
          CslClassDef c;
          c.name = cname;
          spec.classes.push_back(std::move(c));
          attr_cls_idx = spec.classes.size() - 1;
          class_idx_by_name[cname] = attr_cls_idx;
        } else {
          attr_cls_idx = cit->second;
        }
        CslAttributeDef a;
        a.name = aname;
        spec.classes[attr_cls_idx].attributes.push_back(std::move(a));
        attr_idx = spec.classes[attr_cls_idx].attributes.size() - 1;
        sec = SecKind::Attribute;
      } else if (hdr.rfind("association.", 0) == 0 && hdr.size() > 12) {
        CslAssociationDef as;
        as.name = hdr.substr(12);
        spec.associations.push_back(std::move(as));
        sec = SecKind::Association;
        idx = spec.associations.size() - 1;
      } else {
        return fail("unknown section '[" + hdr + "]'");
      }
      continue;
    }

    const std::size_t eq = t.find('=');
    if (eq == std::string::npos) return fail("expected key = value");
    const std::string key = to_lower_ascii(trim(std::string_view(t).substr(0, eq)));
    const std::string val = trim(std::string_view(t).substr(eq + 1));

    switch (sec) {
      case SecKind::None:
        return fail("key outside any section");
      case SecKind::Schema:
        if (key == "package_name" || key == "name") spec.package_name = val;
        else if (key == "version") spec.version = val;
        else return fail("unknown [schema] key '" + key + "'");
        break;
      case SecKind::Sample: {
        auto& vs = spec.value_samples[idx];
        if (key == "type") {
          const std::string k = to_lower_ascii(val);
          if (k == "integer") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::Integer; }
          else if (k == "positiveinteger") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::PositiveInteger; }
          else if (k == "nonnegativeinteger") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::NonNegativeInteger; }
          else if (k == "real") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::Real; }
          else if (k == "boolean") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::Boolean; }
          else if (k == "characterstring") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::CharacterString; }
          else if (k == "date") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::Date; }
          else if (k == "time") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::Time; }
          else if (k == "datetime") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::DateTime; }
          else if (k == "truncateddate" || k == "s100_truncateddate") { vs.is_derived = false; vs.primitive_type = CslPrimitiveType::TruncatedDate; }
          else if (k == "uri") { vs.is_derived = true; vs.derived_type = CslDerivedType::Uri; }
          else if (k == "url") { vs.is_derived = true; vs.derived_type = CslDerivedType::Url; }
          else if (k == "urn") { vs.is_derived = true; vs.derived_type = CslDerivedType::Urn; }
          else if (k == "supportfileuri" || k == "support_file_uri") { vs.is_derived = true; vs.derived_type = CslDerivedType::SupportFileUri; }
          else return fail("invalid sample type '" + val + "'");
        } else if (key == "literal" || key == "value") {
          vs.literal = val;
        } else return fail("unknown [sample] key '" + key + "'");
        break;
      }
      case SecKind::Range: {
        auto& r = spec.ranges[idx];
        if (key == "closure") {
          if (!parse_interval_type(val, &r.closure)) return fail("invalid closure");
        } else if (key == "lower") {
          if (!parse_double(val, &r.lower)) return fail("invalid lower");
          r.has_lower = true;
        } else if (key == "upper") {
          if (!parse_double(val, &r.upper)) return fail("invalid upper");
          r.has_upper = true;
        } else return fail("unknown [range] key '" + key + "'");
        break;
      }
      case SecKind::Measure: {
        auto& m = spec.measures[idx];
        if (key == "kind") m.kind = val;
        else if (key == "value") { if (!parse_double(val, &m.value)) return fail("invalid measure value"); }
        else if (key == "uom_name" || key == "uom") m.uom.name = val;
        else if (key == "uom_definition") m.uom.definition = val;
        else if (key == "uom_symbol") m.uom.symbol = val;
        else return fail("unknown [measure] key '" + key + "'");
        break;
      }
      case SecKind::IndeterminateDate: {
        auto& id = spec.indeterminate_dates[idx];
        if (key == "position") {
          const std::string k = to_lower_ascii(val);
          if (k == "before") id.position = CslIndeterminatePosition::Before;
          else if (k == "after") id.position = CslIndeterminatePosition::After;
          else return fail("invalid indeterminate position");
        } else if (key == "value") id.value = val;
        else return fail("unknown [indeterminate_date] key '" + key + "'");
        break;
      }
      case SecKind::Instant: {
        auto& inst = spec.instants[idx];
        if (key == "date") inst.date = val;
        else if (key == "time") inst.time = val;
        else if (key == "date_time" || key == "datetime") inst.date_time = val;
        else return fail("unknown [instant] key '" + key + "'");
        break;
      }
      case SecKind::Period: {
        auto& per = spec.periods[idx];
        if (key == "closure") {
          if (!parse_interval_type(val, &per.closure)) return fail("invalid period closure");
        } else if (key == "begin_date") { per.has_begin = true; per.begin.date = val; }
        else if (key == "begin_datetime") { per.has_begin = true; per.begin.date_time = val; }
        else if (key == "end_date") { per.has_end = true; per.end.date = val; }
        else if (key == "end_datetime") { per.has_end = true; per.end.date_time = val; }
        else return fail("unknown [period] key '" + key + "'");
        break;
      }
      case SecKind::Class: {
        auto& c = spec.classes[idx];
        if (key == "stereotype") {
          const std::string k = to_lower_ascii(val);
          if (k == "none") c.stereotype = CslStereotype::None;
          else if (k == "interface") c.stereotype = CslStereotype::Interface;
          else if (k == "type") c.stereotype = CslStereotype::Type;
          else if (k == "enumeration") c.stereotype = CslStereotype::Enumeration;
          else if (k == "metaclass") c.stereotype = CslStereotype::MetaClass;
          else if (k == "datatype") c.stereotype = CslStereotype::DataType;
          else if (k == "codelist") c.stereotype = CslStereotype::Codelist;
          else return fail("invalid stereotype '" + val + "'");
        } else if (key == "super_classes") c.super_classes = split_trimmed(val, ',');
        else if (key == "has_operations") { if (!parse_bool(val, &c.has_operations)) return fail("invalid bool"); }
        else if (key == "literals") c.literals = split_trimmed(val, ',');
        else if (key == "codelist_type") {
          const std::string k = to_lower_ascii(val);
          if (k == "openenumeration" || k == "open_enumeration") c.codelist_type = CslCodelistType::OpenEnumeration;
          else if (k == "closeddictionary" || k == "closed_dictionary") c.codelist_type = CslCodelistType::ClosedDictionary;
          else if (k == "opendictionary" || k == "open_dictionary") c.codelist_type = CslCodelistType::OpenDictionary;
          else return fail("invalid codelist_type");
        } else if (key == "codelist_uri") c.codelist_uri = val;
        else return fail("unknown [class] key '" + key + "'");
        break;
      }
      case SecKind::Attribute: {
        auto& a = spec.classes[attr_cls_idx].attributes[attr_idx];
        if (key == "type_name" || key == "type") a.type_name = val;
        else if (key == "visibility") {
          const std::string k = to_lower_ascii(val);
          if (k == "public" || k == "+") a.visibility = CslVisibility::Public;
          else if (k == "protected" || k == "#") a.visibility = CslVisibility::Protected;
          else if (k == "private" || k == "-") a.visibility = CslVisibility::Private;
          else if (k == "derived" || k == "/") { a.visibility = CslVisibility::Derived; a.is_derived = true; }
          else return fail("invalid visibility");
        } else if (key == "is_derived") { if (!parse_bool(val, &a.is_derived)) return fail("invalid bool"); }
        else if (key == "is_read_only") { if (!parse_bool(val, &a.is_read_only)) return fail("invalid bool"); }
        else if (key == "is_ordered") { if (!parse_bool(val, &a.is_ordered)) return fail("invalid bool"); }
        else if (key == "initial_value") a.initial_value = val;
        else if (key == "multiplicity") { if (!parse_multiplicity(val, &a.multiplicity)) return fail("invalid multiplicity"); }
        else return fail("unknown [attribute] key '" + key + "'");
        break;
      }
      case SecKind::Association: {
        auto& as = spec.associations[idx];
        if (key == "kind") {
          const std::string k = to_lower_ascii(val);
          if (k == "association") as.kind = CslAssociationKind::Association;
          else if (k == "aggregation") as.kind = CslAssociationKind::Aggregation;
          else if (k == "composition") as.kind = CslAssociationKind::Composition;
          else return fail("invalid association kind");
        } else if (key == "has_direction") {
          if (!parse_bool(val, &as.has_direction)) return fail("invalid bool");
        } else if (key == "ends") {
          // format: ClassName:role:0..1[:container]; ...
          for (const auto& entry : split_trimmed(val, ';')) {
            const auto parts = split_trimmed(entry, ':');
            if (parts.size() < 3) return fail("invalid association end '" + entry + "'");
            CslAssociationEnd e;
            e.class_name = parts[0];
            e.role_name = (parts[1] == "-") ? "" : parts[1];
            if (!parse_multiplicity(parts[2], &e.multiplicity)) return fail("invalid end multiplicity");
            if (parts.size() >= 4 && to_lower_ascii(parts[3]) == "container") e.is_container = true;
            as.ends.push_back(std::move(e));
          }
        } else return fail("unknown [association] key '" + key + "'");
        break;
      }
    }
  }

  *out = std::move(spec);
  return true;
}

bool load_conceptual_schema_file(const std::filesystem::path& path,
                                 ConceptualSchemaSpec* out,
                                 std::string* error) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs.is_open()) {
    if (error) *error = "cannot open file: " + path.string();
    return false;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return parse_conceptual_schema_ini(oss.str(), out, error);
}

std::string format_conceptual_schema_text(const ConceptualSchemaReport& report) {
  std::ostringstream oss;
  const char* vstr = (report.verdict == CslVerdict::Valid)
                         ? "VALID"
                         : (report.verdict == CslVerdict::Warning ? "WARNING" : "INVALID");
  oss << "S-100 Part 1 Conceptual Schema Language (CSL) Audit\n";
  oss << "Package: " << report.package_name << " (Version: " << report.version << ")\n";
  oss << "Verdict: " << vstr << "\n";
  oss << "Counts: Samples=" << report.sample_count
      << " Ranges=" << report.range_count
      << " Measures=" << report.measure_count
      << " Temporals=" << report.temporal_count
      << " Classes=" << report.class_count
      << " Associations=" << report.association_count << "\n";
  oss << "Issues: Invalid=" << report.invalid_issue_count
      << " Warning=" << report.warning_issue_count << "\n";
  for (const auto& d : report.diagnostics) {
    oss << "  [" << (d.severity == CslIssueSeverity::Invalid ? "INVALID" : "WARNING")
        << "] " << d.code << " (§" << d.clause << ") " << d.subject
        << ": " << d.detail << "\n";
  }
  return oss.str();
}

} // namespace s100
