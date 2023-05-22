/*
 * license.cc
 *
  * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <napi.h>

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/hmac.h>

#include <boost/function.hpp>
#include <boost/utility.hpp>

#include <iostream>

namespace {
  #define RS_EXPORT_FUNCTION(__NAME__, __FUNCTION__) \
  exports.Set(                                     \
    Napi::String::New(env, __NAME__),              \
    Napi::Function::New(env, __FUNCTION__)         \
  )
  class BIOFreeAllScope : boost::noncopyable
  {
  public:
    explicit BIOFreeAllScope(BIO* pMem)
        : pMem_(pMem)
    {
    }

    ~BIOFreeAllScope()
    {
        ::BIO_free_all(pMem_);
    }
  private:
    BIO* pMem_;
  };
}

namespace rstudio {
namespace license {
namespace {

bool base64Encode(const unsigned char* in_data, int in_length, std::string& out_encoded)
{
   // allocate BIO
   BIO* pB64 = ::BIO_new(BIO_f_base64());
   if (pB64 == nullptr)
      return false;

   // no newlines
   BIO_set_flags(pB64, BIO_FLAGS_BASE64_NO_NL);

   // make sure it is freed prior to exit from the function
   BIOFreeAllScope freeB64Scope(pB64);

   // allocate memory stream
   BIO* pMem = ::BIO_new(BIO_s_mem());
   if (pMem == nullptr)
      return false;

   // tie the stream to the b64 stream
   pB64 = ::BIO_push(pB64, pMem);

   // perform the encoding
   int written = ::BIO_write(pB64, in_data, in_length);
   if (written != in_length)
      return false;

   // flush all writes
   int result = BIO_flush(pB64);
   if (result <= 0)
      return false;

   // seek to beginning of memory stream
   result = BIO_seek(pMem, 0);
   if (result == -1)
      return false;

   // read the memory stream
   std::vector<char> buffer(in_length * 2); // plenty more than len * 1.37 + padding
   int bytesRead = ::BIO_read(pMem, &buffer[0], static_cast<int>(buffer.capacity()));
   if (bytesRead < 0 && ::ERR_get_error() != 0)
      return false;

   // copy to out param
   buffer.resize(bytesRead);
   out_encoded.assign(buffer.begin(), buffer.end());

   // return success
   return true;
}

std::string computeSignatureImpl(const std::string& message)
{
  std::string encodedSig;
  bool result = false;

  unsigned char k[] = { 169, 111, 224,  24, 159, 202, 177, 179,
                         84,  92,  68, 106,  17, 247, 163 };
  std::vector<unsigned char> key(k, k + 15);
  std::vector<unsigned char> pHMAC;

  // copy data into data vector
  std::vector<unsigned char> dataVector;
  std::copy(message.begin(), message.end(), std::back_inserter(dataVector));

  // perform the hash
  unsigned int md_len = 0;
  pHMAC.resize(EVP_MAX_MD_SIZE);
  unsigned char* pResult = ::HMAC(EVP_sha256(),
                                  &(key[0]),
                                  static_cast<int>(key.size()),
                                  &(dataVector[0]),
                                  dataVector.size(),
                                  &(pHMAC.operator[](0)),
                                  &md_len);

  pHMAC.resize(md_len);
  base64Encode(&pHMAC.front(), static_cast<int>(pHMAC.size()), encodedSig);

  return encodedSig;
}

Napi::Value computeSignature(const Napi::CallbackInfo& info)
{
  std::string message = info[0].As<Napi::String>().Utf8Value();
  std::string signature = computeSignatureImpl(message);

  return Napi::String::From(info.Env(), signature);
}

}
}
}

Napi::Object Init(Napi::Env env, Napi::Object exports) {

   RS_EXPORT_FUNCTION("computeSignature", rstudio::license::computeSignature);

   return exports;

}

NODE_API_MODULE(rstudio, Init)
