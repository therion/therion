/**
 * @file thexception.h
 * String exception class.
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

#pragma once

#include "thdiag.h"

#include <stdexcept>
#include <string>
#include <vector>

/**
 * Therion exception class.
 *
 * Besides the message text, the exception carries the structured part of
 * the message (source location, referred objects) for the diagnostics file.
 */
class thexception : public std::runtime_error {
    std::string message;  ///< Message text without the location prefix.
    thdiag_info info;  ///< Structured part of the message.
public:
    /**
     * @param msg Exception message.
     */
    explicit thexception(const std::string& msg);
    /**
     * @param msg Exception message.
     * @param objects Objects the message refers to.
     */
    thexception(const std::string& msg, std::vector<thdiag_object> objects);
    /**
     * @param msg Exception message.
     * @param e Exception to be chained.
     */
    thexception(const std::string& msg, const std::exception& e);
    /**
     * Message located in the input; the text is "file [line] -- msg".
     * @param src Location (and objects) of the message.
     * @param msg Exception message.
     */
    thexception(const thdiag_info& src, const std::string& msg);
    /**
     * Locate a chained exception in the input; the text is
     * "file [line] -- e.what()". If e is already located, its location is kept
     * in the structured part.
     * @param src Location of the message.
     * @param e Exception to be chained.
     */
    thexception(const thdiag_info& src, const std::exception& e);
    /**
     * Located message with a chained exception; the text is
     * "file [line] -- msg -- e.what()".
     * @param src Location of the message.
     * @param msg Exception message.
     * @param e Exception to be chained.
     */
    thexception(const thdiag_info& src, const std::string& msg, const std::exception& e);
    /**
     * Return the message text without the location prefix.
     */
    const std::string& get_message() const;
    /**
     * Return the structured part of the message.
     */
    const thdiag_info& get_info() const;
};
