/**
 * @file therion.cxx
 */
  
/* Copyright (C) 2000 Stacho Mudrak
 * 
 * $Date: $
 * $RCSfile: $
 * $Revision: $
 *
 * -------------------------------------------------------------------- 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301 USA
 * --------------------------------------------------------------------
 */
 
#include "therion.h"

#include "thconfig.h"
#include "thinit.h"
#include "thpoint.h"
#include "thline.h"
#include "tharea.h"
#include "thlang.h"
#include "thparse.h"
#include "thlog.h"
#include "thdiag.h"
#include "thexception.h"

#include <cstring>
#include <format>
#include <print>

int therion_exit_state = 2;

bool thverbose_mode = true;

bool thtext_inline = false;

char * thexecute_cmd = NULL;

namespace {

// text: as printed; message and info: as recorded for the diagnostics file
[[noreturn]] void therror_impl(std::string_view text, std::string_view message, const thdiag_info& info, [[maybe_unused]] const std::source_location loc)
{
  try {
    get_thdiag().add(thdiag_severity::error, message, info);
  } catch (...) {
    std::fprintf(stderr, "unable to record error for diagnostics file\n");
  }
#ifdef THDEBUG
  thprint2err(std::format("{}{} ({}:{}): error -- ", (thtext_inline ? "\n" : ""), thexecute_cmd, thexecute_cmd, loc.file_name(), loc.line()));
#else
  thprint2err(std::format("{}{}: error -- ", (thtext_inline ? "\n" : ""), thexecute_cmd));
#endif
  thprint2err(text);
  thprint2err("\n");
  get_thdiag().write(true);
  thpause_exit();
  therion_exit_state = 0;
  thexit(EXIT_FAILURE);
}

}

void therror(std::string_view message, const std::source_location loc)
{
  therror_impl(message, message, {}, loc);
}

void therror(const std::exception& e, const std::source_location loc)
{
  if (const auto* te = dynamic_cast<const thexception*>(&e))
    therror_impl(te->what(), te->get_message(), te->get_info(), loc);
  therror_impl(e.what(), e.what(), {}, loc);
}

void therror(const thdiag_info& info, std::string_view message, const std::source_location loc)
{
  therror_impl(info.text_prefix() + std::string(message), message, info, loc);
}

void thwarning(std::string_view message, const std::source_location loc)
{
  thwarning({}, message, loc);
}

void thwarning(const thdiag_info& info, std::string_view message, [[maybe_unused]] const std::source_location loc)
{
  get_thdiag().add(thdiag_severity::warning, message, info);
#ifdef THDEBUG
  thprint2err(std::format("{}{} ({}:{}): warning -- ", (thtext_inline ? "\n" : ""), thexecute_cmd, loc.file_name(), loc.line()));
#else
  thprint2err(std::format("{}{}: warning -- ", (thtext_inline ? "\n" : ""), thexecute_cmd));
#endif
  thprint2err(info.text_prefix());
  thprint2err(message);
  thprint2err("\n");
  therion_exit_state = 1;
}

static void thprint_impl(const bool verbose, FILE* f, std::string_view msg)
{
  thlog(msg);
  if (verbose) {
    std::print(f, "{}", msg);
  }
}

void thprint(std::string_view msg)
{
  thprint_impl(thverbose_mode, stdout, msg);
}

void thprint2err(std::string_view msg) noexcept
{
  try
  {
    thprint_impl(true, stderr, msg);
  }
  catch(const std::exception& e)
  {
    std::fprintf(stderr, "error occurred while reporting another error: %s\n", e.what());
  }
  catch (...)
  {
    std::fprintf(stderr, "unknown error occurred while reporting another error\n");
  }
}

void thprint_environment() {
  thprint(std::format("\n\nINIT={}\n",thcfg.get_initialization_path()));
  thprint(std::format("SOURCE={}\n\n",thcfg.get_search_path()));
  thprint(std::format("CAVERN={}\n",thini.get_path_cavern()));
  thprint(std::format("METAPOST={}\n",thini.get_path_mpost()));
  thprint(std::format("PDFTEX={}\n",thini.get_path_pdftex()));
}


void thprint_xtherion() {
  bool already_exported;
  int i, j, l;
  const char * lngstr, *trnstr, * tsrc;
  std::string tdst;
  std::string tss;
  thprint("set xth(point_types) {\n");
  for(i = 0; thtt_point_types[i].tok != TT_POINT_TYPE_UNKNOWN; i++) {
    already_exported = false;
    for(j = 0; j < i; j++) {
      if (thtt_point_types[i].tok == thtt_point_types[j].tok) {
        already_exported = true;
        break;
      }
    }
    if (!already_exported) {
      thprint(std::format("\t{}\n",thtt_point_types[i].s));
    }
  }
  thprint("}\n\nset xth(line_types) {\n");
  for(i = 0; thtt_line_types[i].tok != TT_LINE_TYPE_UNKNOWN; i++) {
    already_exported = false;
    for(j = 0; j < i; j++) {
      if (thtt_line_types[i].tok == thtt_line_types[j].tok) {
        already_exported = true;
        break;
      }
    }
    if (!already_exported) {
      thprint(std::format("\t{}\n",thtt_line_types[i].s));
    }
  }
  thprint("}\n\nset xth(area_types) {\n");
  for(i = 0; thtt_area_types[i].tok != TT_AREA_TYPE_UNKNOWN; i++) {
    already_exported = false;
    for(j = 0; j < i; j++) {
      if (thtt_area_types[i].tok == thtt_area_types[j].tok) {
        already_exported = true;
        break;
      }
    }
    if (!already_exported) {
      thprint(std::format("\t{}\n",thtt_area_types[i].s));
    }
  }
  thprint("}\n");

  tss = "";
  const thstok * x = thlang_get_text_table();
  while (x->s != NULL) {
    tsrc = x->s;
    l = 0;
    lngstr = thlang_getid(l);
    while (strlen(lngstr) > 0) {
      trnstr = thT(tsrc, l);
      if (strcmp(trnstr, tsrc) != 0) {
        thdecode_tcl(&tdst, trnstr);
        tss += "::msgcat::mcset ";
        tss += lngstr;
        tss += " \"";
        tss += tsrc;
        tss += "\" [encoding convertfrom utf-8 \"";
        tss += tdst.c_str();
        tss += "\"]\n";
      }
      l++;
      lngstr = thlang_getid(l);
    }      
    x = &(x[1]);
  }
  thprint(std::format("\n{}", tss));
}


void thprint_xth_lines() {
}


void thpause_exit() {
#ifdef THWIN32
  if (thverbose_mode && (!(thcfg.generate_xthcfg))) {
    thprint("Press ENTER to exit!");
    getchar();
  }
#endif
}


void thexit(int exit_code)
{
  if (exit_code == EXIT_FAILURE) thcfg.xth_save();
  get_thdiag().write(exit_code != EXIT_SUCCESS);
  exit(exit_code);
}

void thassert(const bool cond, const std::source_location loc)
{
  if (!cond) {
    thprint2err(std::format("{}{} ({}:{}): assertion failed ", (thtext_inline ? "\n" : ""), thexecute_cmd, loc.file_name(), loc.line()));
    std::exit(EXIT_FAILURE);
  }
}
