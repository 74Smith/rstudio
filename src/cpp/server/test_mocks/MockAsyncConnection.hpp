#include <core/http/AsyncConnection.hpp>
#include <core/http/Request.hpp>
#include <shared_core/Error.hpp>
#include <boost/asio/io_service.hpp>

namespace rstudio {
namespace server {
namespace test_mocks {

using namespace rstudio::core;

class MockAsyncConnection : public core::http::AsyncConnection
{
 public:
   MockAsyncConnection(const http::Request& request)
   {
      request_.assign(request);
   }

   bool writeReponseCalled{false};

   virtual boost::asio::io_service& ioService() override { return ioService_; }

   virtual const core::http::Request& request() const override
   {
      return request_;
   }

   virtual core::http::Response& response() override { return response_; }

   virtual void writeResponse(bool close, Socket::Handler handler) override
   {
      writeReponseCalled = true;
   }

   virtual void writeResponse(const http::Response& response,
                              bool close,
                              const http::Headers& extraHeaders,
                              Socket::Handler handler) override
   {
   }

   virtual void writeResponseHeaders(Socket::Handler handler) override {}
   virtual void writeError(const Error& error) override {}
   virtual void continueParsing() override {}
   virtual void setData(const boost::any& data) override {}
   virtual boost::any getData() override { return boost::any(); }
   virtual const std::string& username() const override { return empty_; }
   virtual void setUsername(const std::string& username) override {}
   virtual const std::string& handlerPrefix() const override { return empty_; }
   virtual void setHandlerPrefix(const std::string& prefix) override {}

   virtual void asyncReadSome(boost::asio::mutable_buffers_1 buffers,
                              Handler handler) override
   {
   }
   virtual void asyncWrite(const boost::asio::const_buffers_1& buffer,
                           Handler handler) override
   {
   }
   virtual void asyncWrite(const std::vector<boost::asio::const_buffer>& buffers,
                           Handler handler) override
   {
   }
   virtual void close() override {}

   virtual boost::asio::io_context::strand& getStrand() override { return *pStrand_; }

 private:
   core::http::Request request_;
   core::http::Response response_;
   boost::asio::io_service ioService_;
   std::string empty_;
   boost::asio::io_context::strand* pStrand_;
};

} // namespace test_mocks
} // namespace server
} // namespace rstudio
