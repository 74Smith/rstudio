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

#include <algorithm>
#include <iterator>

#include <openssl/hmac.h>

namespace {
  #define RS_EXPORT_FUNCTION(__NAME__, __FUNCTION__) \
  exports.Set(                                     \
    Napi::String::New(env, __NAME__),              \
    Napi::Function::New(env, __FUNCTION__)         \
  )

  class BIOFreeAllScope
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

    BIOFreeAllScope(const BIOFreeAllScope&) = delete;
    BIOFreeAllScope& operator=(const BioFreeAllScope&) = delete;

  private:
    BIO* pMem_;
  };
}

namespace rstudio {
namespace license {
namespace {

const int KEY_SIZE = 15;

std::vector<unsigned char> computeSignatureImpl(const std::string& message)
{
   unsigned char k[KEY_SIZE] = { 169, 111, 224,  24, 159, 202, 177, 179,
                                  84,  92,  68, 106,  17, 247, 163 };
   std::vector<unsigned char> key(k, k + KEY_SIZE);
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

   if (pResult == nullptr)
      return std::vector<unsigned char>();

   pHMAC.resize(md_len);
   std::vector<unsigned char> result;
   int dataSize = static_cast<int>(pHMAC.size());
   result.resize(dataSize);
   std::copy(&pHMAC.front(), &pHMAC.front() + dataSize, result.begin());
   return result;
}

Napi::Value computeSignature(const Napi::CallbackInfo& info)
{
   std::string message = info[0].As<Napi::String>().Utf8Value();
   std::vector<unsigned char> signature = computeSignatureImpl(message);

   return Napi::Buffer<unsigned char>::Copy(info.Env(), signature.data(), signature.size());
}

}
}
}

Napi::Object Init(Napi::Env env, Napi::Object exports) {

   RS_EXPORT_FUNCTION("computeSignature", rstudio::license::computeSignature);

   return exports;

}

NODE_API_MODULE(rstudio, Init)
