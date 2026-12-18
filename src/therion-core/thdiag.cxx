#include "thdiag.h"
#include "therion.h"
#include "thdatabase.h"
#include "thobjectname.h"
#include "thsurvey.h"
#include "thversion.h"

#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <system_error>

thdiag_info::thdiag_info(const thobjectsrc & src, std::vector<thdiag_object> objs)
  : has_source(true), file(src.name != nullptr ? src.name : ""), line(src.line), objects(std::move(objs))
{}

thdiag_info::thdiag_info(std::vector<thdiag_object> objs)
  : objects(std::move(objs))
{}

std::string thdiag_info::text_prefix() const
{
  if (!this->has_source)
    return {};
  return std::format("{} [{}] -- ", this->file, this->line);
}

void thdiag::add(thdiag_severity severity, std::string_view message, const thdiag_info & info)
{
  this->records.push_back({severity, std::string(message), info});
  // e.g. a warning from a destructor of a global object at exit
  if (this->written)
    this->write(this->written_failed);
}

const std::vector<thdiag_record> & thdiag::get_records() const
{
  return this->records;
}

void thdiag::set_output_file(std::string_view file_name)
{
  std::error_code ec;
  // therion changes the working directory while it runs MetaPost and TeX
  auto path = std::filesystem::absolute(std::filesystem::path(file_name), ec);
  if (ec)
    path = std::filesystem::path(file_name);
  this->output_file = path.string();
  if (std::filesystem::is_regular_file(path, ec))
    std::filesystem::remove(path, ec);
}

namespace {

// Length of the valid UTF-8 sequence starting at s[i], or 0 if it is not valid.
size_t thdiag_utf8_length(std::string_view s, size_t i)
{
  const auto c = static_cast<unsigned char>(s[i]);
  size_t len;
  unsigned char lo = 0x80, hi = 0xBF;  // allowed range of the second byte
  if (c < 0x80)
    return 1;
  else if (c >= 0xC2 && c <= 0xDF)
    len = 2;
  else if (c >= 0xE0 && c <= 0xEF) {
    len = 3;
    if (c == 0xE0) lo = 0xA0;  // overlong
    if (c == 0xED) hi = 0x9F;  // surrogates
  }
  else if (c >= 0xF0 && c <= 0xF4) {
    len = 4;
    if (c == 0xF0) lo = 0x90;  // overlong
    if (c == 0xF4) hi = 0x8F;  // above U+10FFFF
  }
  else
    return 0;
  if (i + len > s.size())
    return 0;
  for (size_t k = 1; k < len; k++) {
    const auto b = static_cast<unsigned char>(s[i + k]);
    if (k == 1 ? (b < lo || b > hi) : (b < 0x80 || b > 0xBF))
      return 0;
  }
  return len;
}

void thdiag_json_member(std::string & out, std::string_view key, std::string_view value)
{
  out += std::format(", {}: {}", thdiag_json_string(key), thdiag_json_string(value));
}

void thdiag_json_object(std::string & out, const thdiag_object & obj)
{
  out += std::format("{{\"type\": {}", thdiag_json_string(obj.type));
  thdiag_json_member(out, "name", obj.name);
  thdiag_json_member(out, "survey", obj.survey);
  if (!obj.reference.empty())
    thdiag_json_member(out, "reference", obj.reference);
  out += "}";
}

}

std::string thdiag_json_string(std::string_view s)
{
  std::string out = "\"";
  for (size_t i = 0; i < s.size();) {
    const auto c = static_cast<unsigned char>(s[i]);
    switch (c) {
      case '"': out += "\\\""; i++; continue;
      case '\\': out += "\\\\"; i++; continue;
      case '\n': out += "\\n"; i++; continue;
      case '\r': out += "\\r"; i++; continue;
      case '\t': out += "\\t"; i++; continue;
      default: break;
    }
    if (c < 0x20) {
      out += std::format("\\u{:04x}", c);
      i++;
      continue;
    }
    const size_t len = thdiag_utf8_length(s, i);
    if (len == 0) {
      out += "\xEF\xBF\xBD";  // U+FFFD replacement character
      i++;
    } else {
      out.append(s.substr(i, len));
      i += len;
    }
  }
  out += "\"";
  return out;
}

std::string thdiag::to_json(bool failed) const
{
  bool any_warning = false;
  for (const auto & r : this->records)
    if (r.severity == thdiag_severity::warning)
      any_warning = true;
  const char * status = failed ? "error" : (any_warning ? "warning" : "ok");

  std::string out = "{\n";
  out += "  \"format\": \"therion-diagnostics\",\n";
  out += "  \"format_version\": 1,\n";
  out += std::format("  \"therion\": {},\n", thdiag_json_string(THVERSION));
  out += std::format("  \"status\": \"{}\",\n", status);
  out += "  \"diagnostics\": [";
  bool first = true;
  for (const auto & r : this->records) {
    out += first ? "\n" : ",\n";
    first = false;
    out += std::format("    {{\"severity\": \"{}\"", r.severity == thdiag_severity::error ? "error" : "warning");
    if (r.info.has_source && !r.info.file.empty())
      thdiag_json_member(out, "file", r.info.file);
    if (r.info.has_source && r.info.line > 0)
      out += std::format(", \"line\": {}", r.info.line);
    thdiag_json_member(out, "message", r.message);
    if (!r.info.objects.empty()) {
      out += ", \"objects\": [";
      for (size_t i = 0; i < r.info.objects.size(); i++) {
        if (i > 0)
          out += ", ";
        thdiag_json_object(out, r.info.objects[i]);
      }
      out += "]";
    }
    out += "}";
  }
  out += first ? "]\n" : "\n  ]\n";
  out += "}\n";
  return out;
}

void thdiag::write(bool failed) noexcept
{
  if (this->output_file.empty())
    return;
  this->written = true;
  this->written_failed = failed;
  std::filesystem::path tmp_path;
  std::error_code ec;
  try {
    // write to a temporary file first, so that a reader never sees half a document
    const std::filesystem::path path(this->output_file);
    tmp_path = path;
    tmp_path += ".tmp";
    {
      std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
      out << this->to_json(failed);
      out.close();
      if (!out)
        throw std::runtime_error(std::format("unable to write {}", tmp_path.string()));
    }
    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
      // the file may exist from an earlier write and not be replaceable on some platforms
      std::error_code ec2;
      if (std::filesystem::is_regular_file(path, ec2))
        std::filesystem::remove(path, ec2);
      std::filesystem::rename(tmp_path, path, ec);
      if (ec)
        throw std::runtime_error(std::format("unable to write {} -- {}", path.string(), ec.message()));
    }
  }
  catch (const std::exception & e) {
    if (!tmp_path.empty())
      std::filesystem::remove(tmp_path, ec);
    std::fprintf(stderr, "%s: error writing diagnostics file -- %s\n", thexecute_cmd != nullptr ? thexecute_cmd : "therion", e.what());
  }
}

thdiag & get_thdiag()
{
  // never destroyed: destructors of other globals (e.g. the temporary
  // directory) may still report warnings at exit
  static thdiag * const diag = new thdiag;
  return *diag;
}

thdiag_object thdiag_station(thobjectname on, thsurvey * ps)
{
  thdiag_object obj;
  obj.type = "station";
  if (on.name != nullptr)
    obj.name = on.name;
  obj.reference = on.print_name();
  // survey in which therion looks for the station
  thsurvey * srv = thdb.get_survey_noexc(on.survey, ps);
  if (srv != nullptr) {
    if (srv->get_full_name() != nullptr)
      obj.survey = srv->get_full_name();
  } else {
    // the survey does not exist; give the name under which it was looked for
    const std::string full_name = thobjectname_print_full_name(obj.reference.c_str(), ps);
    const auto at = full_name.find('@');
    if (at != std::string::npos)
      obj.survey = full_name.substr(at + 1);
  }
  return obj;
}

thdiag_object thdiag_station(const char * name, thsurvey * ps)
{
  thdiag_object obj;
  obj.type = "station";
  if (name != nullptr)
    obj.name = name;
  if ((ps != nullptr) && (ps->get_full_name() != nullptr))
    obj.survey = ps->get_full_name();
  return obj;
}
