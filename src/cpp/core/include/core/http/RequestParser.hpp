/*
 * RequestParser.hpp
 *
 * Copyright (C) 2009-11 by RStudio, Inc.
 * Copyright (c) 2003-2008 Christopher M. Kohlhoff (chris at kohlhoff dot com)
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef CORE_HTTP_REQUEST_PARSER_HPP
#define CORE_HTTP_REQUEST_PARSER_HPP

#include <boost/algorithm/string.hpp>
#include <boost/function.hpp>
#include <boost/optional.hpp>

#include <core/http/FormData.hpp>
#include <core/http/Header.hpp>
#include <core/http/Request.hpp>

#include <core/Log.hpp>

namespace rstudio {
namespace core {
namespace http {

/// Parser for incoming requests.
class RequestParser
{
public:
  /// Construct ready to parse the request method.
  RequestParser();

  /// Reset to initial parser state.
  void reset();

  // enum for parse results
  enum status
  {
     incomplete,
     headers_parsed,
     pause,
     complete,
     form_complete,
     error
  };

  void setFormHandler(const FormHandler& handler)
  {
     formHandler_ = handler;
     hasFormHandler_ = static_cast<bool>(handler);

     // prep form buffers so we do not waste cycles resizing buffers
     formRawBuffer_.reserve(MAX_BUFFER_SIZE);
  }

  template <typename Buffer>
  status parse(Request& req, Buffer* begin, Buffer* end)
  {
    Buffer* originalBegin = begin;

    if (bufferPos_ >= 0)
    {
       if (parsingBody_)
       {
          if (contentLength_ == 0)
          {
             cleanup();
             return complete;
          }
       }

       begin += bufferPos_;
       bufferPos_ = -1;
    }

    if (parsingBody_ && isForm_ && hasFormHandler_)
    {
       status st = consumeForm(req, begin, end);
       if (st == error || st == form_complete)
       {
          cleanup();
          return st;
       }
       else if (st == pause)
       {
          paused_ = true;
       }

       return st;
    }

    while (begin != end)
    {
       // header parsing
       if (!parsingBody_)
       {
          status st = consume(req, *begin++);
          if ( st == error )
          {
             cleanup();
             return st ;
          }
          else if ( st == complete  )
          {
             // if we have a body then continue parsing it
             if (contentLength_ > 0)
             {
                if (req.contentType().find("multipart/form-data") != std::string::npos)
                {
                   parseFormMetadata(req);
                   isForm_ = true;
                   state_ = expecting_form_boundary;
                }
             }

             // save buffer position so we can continue parsing the body when reinvoked
             parsingBody_ = true ;
             bufferPos_ = begin - originalBegin;
             return headers_parsed;
          }
       }
       // body parsing
       else
       {
          if (contentLength_ == 0)
          {
             cleanup();
             return complete;
          }
          else
          {
             if (checkContentLength_)
             {
                if (contentLength_ > maxContentLength && !formHandler_)
                {
                   // request will be buffered entirely in memory and exceeds the max size we can accept
                   LOG_ERROR_MESSAGE("Max content length exceeded for request with uri " + req.uri_);
                   cleanup();
                   return error;
                }

                checkContentLength_ = false;
             }

             req.body_.push_back(*begin++) ;
             if (req.body_.size() == contentLength_)
             {
                cleanup();
                return complete ;
             }
          }
       }
    }

    bufferPos_ = -1;
    return incomplete ;
  }

private:
  static constexpr uint64_t defaultMaxBufferSize = 1024*1024; // 1 MB
  static constexpr uint64_t maxContentLength = 100*1024*1024; // 100 MB

  /// Handle the next character of input.
  status consume(Request& req, char input);

  void parseFormMetadata(const Request& req);

  void cleanup();

  /// Check if a byte is an HTTP character.
  static bool is_char(int c);

  /// Check if a byte is an HTTP control character.
  static bool is_ctl(int c);

  /// Check if a byte is defined as an HTTP tspecial character.
  static bool is_tspecial(int c);

  /// Check if a byte is a digit.
  static bool is_digit(int c);

  /// Handle the next set of bytes for multipart forms
  template <typename Buffer>
  RequestParser::status consumeForm(Request& req, Buffer* begin, Buffer* end)
  {
     if (!paused_)
     {
        // bulk transfer all of the read bytes into the raw buffer
        copyRangeToBuffer(begin, end, formRawBuffer_, formRawBuffer_.size());
        bodyBytesRead_ += (end - begin);
     }
     else
        paused_ = false;

     // only process data when we have read the entire request or a full buffer
     if (bodyBytesRead_ >= contentLength_ ||
         formRawBuffer_.size() >= MAX_BUFFER_SIZE)
     {
        for (auto index = formIndex_; index != formRawBuffer_.size();)
        {
           char input = formRawBuffer_.at(index);
           switch(state_)
           {
              case expecting_form_boundary:
              {
                 if (formBoundary_.at(boundaryPos_++) != input)
                    return status::error;
                 if (boundaryPos_ >= formBoundary_.size())
                 {
                    boundaryPos_ = 0;
                    state_ = expecting_newline_form_data;
                 }
                 ++index;
                 break;
              }

              case expecting_newline_form_data:
              {
                 if (input != '\r')
                    return status::error;
                 state_ = expecting_newline_3;
                 ++index;
                 break;
              }

              case expecting_newline_3:
              {
                 if (input != '\n')
                    return status::error;
                 state_ = expecting_form_headers;
                 ++index;
                 break;
              }

              case expecting_form_headers:
              {
                 if (input != '\r' &&
                     input != '\n')
                 {
                    formHeaderBuffer_.push_back(input);
                 }
                 else if (input == '\n')
                 {
                    if (formHeaderBuffer_.empty())
                    {
                       formDataStartIndex_ = (index + 1) >= formRawBuffer_.size() ? 0 : index + 1;
                       state_ = expecting_form_data;
                       ++index;
                       break;
                    }

                    // parse headers
                    std::istringstream partStream(formHeaderBuffer_);
                    partStream.unsetf(std::ios::skipws);
                    http::parseHeaders(partStream, &formHeaders_);

                    formHeaderBuffer_.clear();
                    state_ = expecting_form_headers;
                 }
                 ++index;
                 break;
              }

              case expecting_form_boundary_end:
              {
                 if (input != '\r' && input != '\n' && input != '-')
                 {
                    return status::error;
                 }
                 else if (input == '\n')
                 {
                    if (formRawBuffer_ == "--\r\n")
                    {
                       // we've reached the end of the form
                       bool keepGoing = formHandler_(FormData(formRawBuffer_), true);
                       if (!keepGoing)
                       {
                          state_ = resuming_form_pause_complete;
                          formIndex_ = index;
                          return status::pause;
                       }

                       return status::form_complete;
                    }
                    else
                    {
                       state_ = expecting_form_headers;
                    }
                 }
                 ++index;
                 break;
              }

              case expecting_form_data:
              {
                 if (!formDataStartIndex_.has_value())
                    formDataStartIndex_ = index;
                 formDataEndIndex_ = index + 1; // buffer copy routine expects that we are pointing past the end

                 if (input == '\n')
                 {
                    checkBoundary_ = true;
                    ++index;
                    break;
                 }

                 if (checkBoundary_)
                 {
                    if (formBoundary_.at(boundaryPos_++) != input)
                    {
                       checkBoundary_ = false;
                       boundaryPos_ = 0;
                    }

                    if (boundaryPos_ >= formBoundary_.size())
                    {
                       checkBoundary_ = false;
                       boundaryPos_ = 0;

                       // remove the boundary from the output (\r\n followed by boundary)
                       formDataEndIndex_ = (index - formBoundary_.size() - 1);

                       // copy form data from raw buffer to separate buffer
                       copyRangeToBuffer(formRawBuffer_.c_str() + formDataStartIndex_.get(),
                                         formRawBuffer_.c_str() + formDataEndIndex_.get(),
                                         formBuffer_,
                                         0);

                       // notify completion of form data
                       bool keepGoing = formHandler_(FormData(formHeaders_, formBuffer_, formRawBuffer_, true), false);
                       if (!keepGoing)
                       {
                          state_ = resuming_form_pause_expect_boundary_end;
                          formIndex_ = index;
                          return status::pause;
                       }

                       formRawBuffer_.erase(formRawBuffer_.begin(), formRawBuffer_.begin() + index + 1);
                       formIndex_ = index = 0;
                       formDataStartIndex_ = formDataEndIndex_ = boost::none;
                       formHeaders_.clear();
                       formBuffer_.clear();

                       state_ = expecting_form_boundary_end;
                       break;
                    }
                 }

                 ++index;
                 break;
              }

              case resuming_form_pause_expect_boundary_end:
              {
                 bool keepGoing = formHandler_(FormData(formHeaders_, formBuffer_, formRawBuffer_, true), false);
                 if (!keepGoing)
                    return status::pause;

                 formHeaders_.clear();
                 formBuffer_.clear();

                 state_ = expecting_form_boundary_end;
                 formRawBuffer_.erase(formRawBuffer_.begin(), formRawBuffer_.begin() + index + 1);
                 formIndex_ = index = 0;
                 formDataStartIndex_ = formDataEndIndex_ = boost::none;
                 break;
              }

              case resuming_form_pause_complete:
              {
                 bool keepGoing = formHandler_(FormData(formRawBuffer_), true);
                 if (!keepGoing)
                    return status::pause;

                 return status::form_complete;
              }

              default:
                 return status::error;
           }
        }

        formIndex_ = formRawBuffer_.size();

        if (!checkBoundary_ && state_ == expecting_form_data)
        {
           // copy form data from raw buffer to separate buffer
           copyRangeToBuffer(formRawBuffer_.c_str() + formDataStartIndex_.get(),
                             formRawBuffer_.c_str() + formDataEndIndex_.get(),
                             formBuffer_,
                             0);

           // notify partial form data
           bool keepGoing = formHandler_(FormData(formHeaders_, formBuffer_, formRawBuffer_, false), false);
           if (!keepGoing)
           {
              state_ = resuming_form_pause_expect_more;
              return status::pause;
           }

           formIndex_ = 0;
           formDataStartIndex_ = formDataEndIndex_ = boost::none;
           formRawBuffer_.clear();
           formBuffer_.clear();
        }
        else if (state_ == resuming_form_pause_expect_more)
        {
           bool keepGoing = formHandler_(FormData(formHeaders_, formBuffer_, formRawBuffer_, false), false);
           if (!keepGoing)
              return status::pause;

           formIndex_ = 0;
           formDataStartIndex_ = formDataEndIndex_ = boost::none;
           formRawBuffer_.clear();
           formBuffer_.clear();

           state_ = expecting_form_data;
        }
     }

     return status::incomplete;
  }

  template <typename Buffer>
  void copyRangeToBuffer(Buffer* begin, Buffer* end, std::string& buffer, uintmax_t bufferOffset)
  {
     auto distance = std::distance(begin, end);
     auto neededCapacity = bufferOffset + distance;
     if (buffer.capacity() < neededCapacity)
        buffer.reserve(neededCapacity);

     buffer.resize(neededCapacity);
     std::memcpy(const_cast<char*>(buffer.c_str() + bufferOffset), begin, distance);
  }


  /// The current state of the parser.
  enum state
  {
    method_start,
    method,
    uri_start,
    uri,
    http_version_h,
    http_version_t_1,
    http_version_t_2,
    http_version_p,
    http_version_slash,
    http_version_major_start,
    http_version_major,
    http_version_minor_start,
    http_version_minor,
    expecting_newline_1,
    header_line_start,
    header_lws,
    header_name,
    space_before_header_value,
    header_value,
    expecting_newline_2,
    expecting_newline_3,
    expecting_form_boundary,
    expecting_form_data,
    expecting_newline_form_data,
    expecting_form_headers,
    expecting_form_boundary_end,
    resuming_form_pause_expect_boundary_end,
    resuming_form_pause_expect_more,
    resuming_form_pause_complete,
  } state_;
  
  uintmax_t contentLength_ ;
  bool parsingContentLength_ ;
  bool parsingBody_ ;
  bool checkContentLength_;

  bool isForm_;
  bool hasFormHandler_;
  FormHandler formHandler_;
  std::string formBuffer_;
  std::string formRawBuffer_;
  std::string formHeaderBuffer_;
  std::string formBoundary_;
  http::Headers formHeaders_;
  size_t boundaryPos_;
  bool checkBoundary_;
  bool paused_;
  ssize_t bufferPos_;
  uintmax_t formIndex_;
  boost::optional<uintmax_t> formDataStartIndex_;
  boost::optional<uintmax_t> formDataEndIndex_;
  uintmax_t bodyBytesRead_;

  size_t MAX_BUFFER_SIZE;
};

} // namespace http
} // namespace core
} // namespace rstudio

#endif // CORE_HTTP_REQUEST_PARSER_HPP
