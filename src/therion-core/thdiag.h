/**
 * @file thdiag.h
 * Machine-readable record of the warnings and errors of a run.
 *
 * Every warning and error reported by therion is also kept here together with
 * its structured part (source file, line and the objects it refers to). If
 * an output file is set (command line option --diagnostics), the records are
 * written to it as a JSON document when therion exits.
 */

#pragma once

#include "thobjectsrc.h"

#include <string>
#include <string_view>
#include <vector>

/**
 * Object a diagnostic message refers to.
 */
struct thdiag_object {
  std::string type;  ///< Object type, e.g. "station".
  std::string name;  ///< Object name without survey.
  std::string survey;  ///< Full name of the survey the object belongs to; empty for the top level.
  std::string reference;  ///< Reference as written in the input; empty if not known.
};

/**
 * Structured part of a diagnostic message.
 */
struct thdiag_info {
  bool has_source = false;  ///< Message refers to a place in the input.
  std::string file;  ///< Input file name.
  unsigned long line = 0;  ///< Input file line.
  std::vector<thdiag_object> objects;  ///< Objects the message refers to.

  thdiag_info() = default;

  /**
   * Message located at the given place in the input.
   */
  thdiag_info(const thobjectsrc & src, std::vector<thdiag_object> objs = {});

  /**
   * Message without a location, referring to the given objects.
   */
  explicit thdiag_info(std::vector<thdiag_object> objs);

  /**
   * Return the location prefix of the message text: "file [line] -- ",
   * or an empty string if the message has no source.
   */
  std::string text_prefix() const;
};

enum class thdiag_severity { warning, error };

/**
 * One reported warning or error.
 */
struct thdiag_record {
  thdiag_severity severity;  ///< Severity.
  std::string message;  ///< Message text without the location prefix.
  thdiag_info info;  ///< Structured part.
};

/**
 * Collector of the diagnostic messages of a run.
 */
class thdiag {

  std::vector<thdiag_record> records;  ///< Messages in the order they were reported.
  std::string output_file;  ///< JSON output file; empty if not requested.
  bool written = false;  ///< File has been written.
  bool written_failed = false;  ///< Run state of the last write.

  public:

  /**
   * Record a message. If the file has already been written (a message
   * reported while therion exits), it is written again.
   */
  void add(thdiag_severity severity, std::string_view message, const thdiag_info & info = {});

  /**
   * Return the recorded messages.
   */
  const std::vector<thdiag_record> & get_records() const;

  /**
   * Set the JSON output file.
   *
   * An existing file of that name is removed at once, so that a file left by
   * an earlier run is never taken for the result of this one: if the file is
   * missing after the run, therion ended abnormally.
   */
  void set_output_file(std::string_view file_name);

  /**
   * Return the JSON document.
   * @param failed Whether the run ended with an error.
   */
  std::string to_json(bool failed) const;

  /**
   * Write the JSON document to the output file, if one is set.
   * May be called more than once; the last call wins.
   * @param failed Whether the run ended with an error.
   */
  void write(bool failed) noexcept;

};

/**
 * Global collector instance.
 */
thdiag & get_thdiag();

/**
 * Return s as a quoted JSON string. Invalid UTF-8 is replaced by U+FFFD.
 */
std::string thdiag_json_string(std::string_view s);

/**
 * Station reference as written in the input.
 *
 * @param on Station reference.
 * @param ps Survey in which the reference is resolved.
 */
thdiag_object thdiag_station(class thobjectname on, class thsurvey * ps);

/**
 * Station of the centreline.
 *
 * @param name Station name.
 * @param ps Survey the station belongs to.
 */
thdiag_object thdiag_station(const char * name, class thsurvey * ps);
