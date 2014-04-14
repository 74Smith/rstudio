/*
 * EventService.hpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009-2012 RStudio Inc. All rights reserved.
 * 
 */

#ifndef LAUNCHER_EVENT_SERVICE_HPP
#define LAUNCHER_EVENT_SERVICE_HPP

#include <string>
#include <iostream>
#include <sstream>
#include <cstdio>

#include <boost/utility.hpp>
#include <boost/function.hpp>
#include <boost/bind.hpp>

#include <boost/asio/io_service.hpp>
#include <boost/asio/posix/stream_descriptor.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/streambuf.hpp>
#include <boost/asio/signal_set.hpp>
#include <boost/asio/placeholders.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>

namespace launcher {

class EventService : boost::noncopyable
{
public:
   EventService(boost::asio::io_service& ioService,
                boost::function<void(const std::string&)> stdInputHandler,
                boost::function<void()> stdInputClosedHandler,
                boost::function<void()> sigChildHandler)
      : ioService_(ioService),
        stdInput_(ioService_, ::dup(STDIN_FILENO)),
        stdInputHandler_(stdInputHandler),
        stdInputClosedHandler_(stdInputClosedHandler),
        signalSet_(ioService_, SIGCHLD),
        sigChildHandler_(sigChildHandler)
   {
      waitForStdInput();
      waitForSigChild();
   }

   boost::asio::io_service& ioService() { return ioService_; }

   core::Error run()
   {
      // run the io service (never returns unless there is an error)
      boost::system::error_code ec;
      ioService_.run(ec);
      if (ec)
         return core::Error(ec, ERROR_LOCATION);

      return core::Success();
   }

private:
   void handleReadStdInput(const boost::system::error_code& error,
                           std::size_t length)
   {

      if (!error)
      {
         // consume up to newline
         std::istream inputStream(&inputBuffer_);
         std::string line;
         std::getline(inputStream, line);
         stdInputHandler_(line);
      }
      else if (error == boost::asio::error::not_found)
      {
         // no newline, consume everything
         std::ostringstream inputStream ;
         if (inputBuffer_.size() > 0)
            inputStream << &inputBuffer_;
         stdInputHandler_(inputStream.str());

         // we don't know of a circumstance where thiw would happen, but this
         // error is handled explicitly in the boost chat client example that
         // demostrates the use of asio::posix::stream_descriptor so we
         // handle it and log a warning
         LOG_WARNING_MESSAGE("No terminator found in input: " +
                             inputStream.str());
      }
      else if (error == boost::asio::error::eof)
      {
          std::clearerr(stdin);
          stdInputClosedHandler_();
      }
      else
      {
         LOG_ERROR(core::Error(error, ERROR_LOCATION));
      }

      waitForStdInput();
   }

   void waitForStdInput()
   {
      boost::asio::async_read_until(stdInput_, inputBuffer_, '\n',
                boost::bind(&EventService::handleReadStdInput, this,
                  boost::asio::placeholders::error,
                  boost::asio::placeholders::bytes_transferred));
   }

   void handleSigChild(const boost::system::error_code& error)
   {
      if (!error)
      {
         sigChildHandler_();
      }
      else
      {
         LOG_ERROR(core::Error(error, ERROR_LOCATION));
      }

      waitForSigChild();
   }

   void waitForSigChild()
   {
      signalSet_.async_wait(
           boost::bind(&EventService::handleSigChild, this,
                                       boost::asio::placeholders::error));
   }

private:
   boost::asio::io_service& ioService_;
   boost::asio::posix::stream_descriptor stdInput_;
   boost::asio::streambuf inputBuffer_;
   boost::function<void(const std::string&)> stdInputHandler_;
   boost::function<void()> stdInputClosedHandler_;
   boost::asio::signal_set signalSet_;
   boost::function<void()> sigChildHandler_;
};

} // namespace launcher

#endif // LAUNCHER_EVENT_SERVICE_HPP
