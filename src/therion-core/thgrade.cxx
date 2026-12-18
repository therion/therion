/**
 * @file thgrade.cxx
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
 
#include "thgrade.h"
#include "thdata.h"
#include "thdatabase.h"
#include "thparse.h"

#include <format>
#include <iostream>
#include <print>

/**
 * Update double value (with check for special values).
 */
static void thupdate_double(double& ov, const double uv)
{
  if (!thisnan(uv)) {
    ov = uv;
  }
}

/**
 * Print number in nan format.
 */
static std::string thprintinfnan(const double number)
{
  if (thisnan(number))
    return "thnan";
  else if (thisinf(number) == 1)
    return "thinf";
  else if (thisinf(number) == -1)
    return "-thinf";
  else
    return std::format("{}", number);
}

thgrade::thgrade()
{
  this->data.reset_data_sd();
  this->update_sd_from_data(true);
}


thgrade::~thgrade()
{
}


int thgrade::get_class_id() 
{
  return TT_GRADE_CMD;
}


bool thgrade::is(int class_id)
{
  if (class_id == TT_GRADE_CMD)
    return true;
  else
    return thdataobject::is(class_id);
}

int thgrade::get_cmd_nargs() 
{
  return 1;
}


const char * thgrade::get_cmd_end()
{
  return "endgrade";
}


const char * thgrade::get_cmd_name()
{
  // insert command name here
  return "grade";
}


thcmd_option_desc thgrade::get_cmd_option_desc(const char * opts)
{
  // no options allowed
  //  int id = thmatch_token(opts, thtt_grade_opt);
  //  if (id == TT_GRADE_UNKNOWN)
  return thdataobject::get_cmd_option_desc(opts);
  //  else
  //    return thcmd_option_desc(id);
}


void thgrade::set(thcmd_option_desc cod, char ** args, int argenc, unsigned long indataline)
{
  switch (cod.id) {

    case 0:
      thsplit_args(& this->db->mbuff_tmp, *args);
      this->set_sd(this->db->mbuff_tmp.get_size(),
        this->db->mbuff_tmp.get_buffer());
      break;
    
    case 1:
      cod.id = TT_DATAOBJECT_NAME;
      [[fallthrough]];
    default:
      thdataobject::set(cod, args, argenc, indataline);
  }
}


void thgrade::self_print_properties(FILE * outf)
{
  thdataobject::self_print_properties(outf);
  fprintf(outf,"thgrade:\n");
  fprintf(outf,"\tlength sd: %f metres\n",thinn(this->dls_length));
  fprintf(outf,"\tbrearing sd: %f degrees\n",thinn(this->dls_bearing));
  fprintf(outf,"\tgradient sd: %f degrees\n",thinn(this->dls_gradient));
  fprintf(outf,"\tcounter sd: %f metres\n",thinn(this->dls_counter));
  fprintf(outf,"\tdepth sd: %f metres\n",thinn(this->dls_depth));
  fprintf(outf,"\tdx sd: %f metres\n",thinn(this->dls_dx));
  fprintf(outf,"\tdy sd: %f metres\n",thinn(this->dls_dy));
  fprintf(outf,"\tdz sd: %f metres\n",thinn(this->dls_dz));
  fprintf(outf,"\tx sd: %f metres\n",thinn(this->dls_x));
  fprintf(outf,"\ty sd: %f metres\n",thinn(this->dls_y));
  fprintf(outf,"\tz sd: %f metres\n",thinn(this->dls_z));
}


void thgrade::set_sd(int nargs, char ** args)
{
  this->data.set_data_sd(nargs, args);
}

int thgrade::get_context()
{
  return (THCTX_SURVEY | THCTX_NONE | THCTX_SCRAP);
}


void thgrade::update_sd_from_data(bool alsonan)
{
  if (alsonan) {
    this->dls_length = this->data.dls_length;
    this->dls_gradient = this->data.dls_gradient;
    this->dls_bearing = this->data.dls_bearing;
    this->dls_counter = this->data.dls_counter;
    this->dls_depth = this->data.dls_depth;
    this->dls_dx = this->data.dls_dx;
    this->dls_dy = this->data.dls_dy;
    this->dls_dz = this->data.dls_dz;
    this->dls_x = this->data.dls_x;
    this->dls_y = this->data.dls_y;
    this->dls_z = this->data.dls_z;
  }
  else {
    thupdate_double(this->dls_length, this->data.dls_length);
    thupdate_double(this->dls_gradient, this->data.dls_gradient);
    thupdate_double(this->dls_bearing, this->data.dls_bearing);
    thupdate_double(this->dls_counter, this->data.dls_counter);
    thupdate_double(this->dls_depth, this->data.dls_depth);
    thupdate_double(this->dls_dx, this->data.dls_dx);
    thupdate_double(this->dls_dy, this->data.dls_dy);
    thupdate_double(this->dls_dz, this->data.dls_dz);
    thupdate_double(this->dls_x, this->data.dls_x);
    thupdate_double(this->dls_y, this->data.dls_y);
    thupdate_double(this->dls_z, this->data.dls_z);
  }
}


void thgrade::update_data_sd(thdata * dp)
{
  thupdate_double(dp->dls_length, this->dls_length);
  thupdate_double(dp->dls_gradient, this->dls_gradient);
  thupdate_double(dp->dls_bearing, this->dls_bearing);
  thupdate_double(dp->dls_counter, this->dls_counter);
  thupdate_double(dp->dls_depth, this->dls_depth);
  thupdate_double(dp->dls_dx, this->dls_dx);
  thupdate_double(dp->dls_dy, this->dls_dy);
  thupdate_double(dp->dls_dz, this->dls_dz);
  thupdate_double(dp->dls_x, this->dls_x);
  thupdate_double(dp->dls_y, this->dls_y);
  thupdate_double(dp->dls_z, this->dls_z);
}

void thgrade::start_insert()
{
  this->update_sd_from_data();
}

void thgrade::self_print_library(std::ostream& out) {
  std::print(out, "\toname = \"{}\";\n", this->get_name());
  std::print(out, "\tpgrade->set(thcmd_option_desc(TT_DATAOBJECT_NAME,1),buffer_to_ptr(oname),0,0);\n");
  thdecode_c(&(this->db->buff_enc), this->get_title());
  std::print(out, "\toname = \"{}\";\n", this->db->buff_enc.c_str());
  std::print(out, "\tpgrade->set(thcmd_option_desc(TT_DATAOBJECT_TITLE,1),buffer_to_ptr(oname),TT_UTF_8,0);\n");
  std::print(out, "\tpgrade->dls_length = {};\n", thprintinfnan(this->dls_length));
  std::print(out, "\tpgrade->dls_bearing = {};\n", thprintinfnan(this->dls_bearing));
  std::print(out, "\tpgrade->dls_gradient = {};\n", thprintinfnan(this->dls_gradient));
  std::print(out, "\tpgrade->dls_counter = {};\n", thprintinfnan(this->dls_counter));
  std::print(out, "\tpgrade->dls_depth = {};\n", thprintinfnan(this->dls_depth));
  std::print(out, "\tpgrade->dls_dx = {};\n", thprintinfnan(this->dls_dx));
  std::print(out, "\tpgrade->dls_dy = {};\n", thprintinfnan(this->dls_dy));
  std::print(out, "\tpgrade->dls_dz = {};\n", thprintinfnan(this->dls_dz));
  std::print(out, "\tpgrade->dls_x = {};\n", thprintinfnan(this->dls_x));
  std::print(out, "\tpgrade->dls_y = {};\n", thprintinfnan(this->dls_y));
  std::print(out, "\tpgrade->dls_z = {};\n", thprintinfnan(this->dls_z));
}

thdata thgrade::data;




