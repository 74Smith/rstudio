#include <gtest/gtest.h>
#include <core/activation/Activation.hpp>
#include <server/gatekeeper/FeatureGating.hpp>
#include <server/gatekeeper/Gatekeeper.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {
namespace tests {

using namespace core;

class MockLicenseImpl : public LicenseInterface
{
 public:
   MockLicenseImpl(activation::LicenseTier tier) : m_tier(tier) {}
   ~MockLicenseImpl() override {}

   activation::LicenseTier getLicenseTier() override
   {
      return m_tier;
   }

 private:
   activation::LicenseTier m_tier;
};

class MockGatekeeper : public Gatekeeper
{
 public:
   MockGatekeeper(activation::LicenseTier tier)
     : Gatekeeper()
   {
      pLicense_ = std::unique_ptr<MockLicenseImpl>(new MockLicenseImpl(tier));
   }
   ~MockGatekeeper() override {}

   void setLicenseTier(activation::LicenseTier tier)
   {
      pLicense_ = std::unique_ptr<MockLicenseImpl>(new MockLicenseImpl(tier));
   }

   activation::LicenseTier getLicenseTier()
   {
       return pLicense_->getLicenseTier();
   }
};

struct LicenseFeaturePair
{
   LicenseFeaturePair(activation::LicenseTier t, bool isAllowed)
      : t(t),
       isAllowed(isAllowed)
   {}

   activation::LicenseTier t;
   bool isAllowed;
};

/**
 * Check feature/license pairs. We throw a message on failure to provide context on
 * test mismatch failures.
 */
void check(core::gatekeeper::Feature feature, std::vector<LicenseFeaturePair> pairs)
{
   for (auto const& p : pairs)
   {
      ASSERT_NO_THROW([&]()
      {
         MockGatekeeper gk(p.t);
         if (gk.isFeatureAllowed(feature, false) == p.isAllowed) {
            return;
         }

         throw std::runtime_error(
             gk.getLicenseFeatureString(feature) + " check mismatch for license " +
                  activation::getLicenseTierString(p.t) +
             ". Expected: " + std::to_string(p.isAllowed) +
             " Got: " + std::to_string(!p.isAllowed));
      }());
   }
}

TEST(GatekeeperTest, CanSetAndGetLicenseTier)
{
   MockGatekeeper gk(activation::RSPLegacy);
   EXPECT_TRUE(gk.getLicenseTier() == activation::RSPLegacy);
   EXPECT_FALSE(gk.getLicenseTier() == activation::Basic);
   EXPECT_FALSE(gk.getLicenseTier() == activation::Enhanced);
   EXPECT_FALSE(gk.getLicenseTier() == activation::Advanced);

   gk.setLicenseTier(activation::Basic);
   EXPECT_TRUE(gk.getLicenseTier() == activation::Basic);

   gk.setLicenseTier(activation::Enhanced);
   EXPECT_TRUE(gk.getLicenseTier() == activation::Enhanced);

   gk.setLicenseTier(activation::Advanced);
   EXPECT_TRUE(gk.getLicenseTier() == activation::Advanced);
}

TEST(GatekeeperTest, LicenseEnumsAreCorrectlyOrdered)
{
   EXPECT_TRUE(activation::RSPLegacy < activation::Basic);
   EXPECT_TRUE(activation::Basic < activation::Enhanced);
   EXPECT_TRUE(activation::Enhanced < activation::Advanced);
}

TEST(GatekeeperTest, AuditingRConsoleIsFeatureGated)
{
   check(core::gatekeeper::Auditing_RConsole, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, AuditingRSessionsIsFeatureGated)
{
   check(core::gatekeeper::Auditing_RSessions, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, AuditedJobIsFeatureGated)
{
   check(core::gatekeeper::Audited_Jobs, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, false),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, DelegatedCredentialsIsFeatureGated)
{
   check(core::gatekeeper::DelegatedCredentials, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, DatabricksIsFeatureGated)
{
   check(core::gatekeeper::Databricks, {
      LicenseFeaturePair(activation::RSPLegacy, false),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, LoadBalancingIsFeatureGated)
{
   check(core::gatekeeper::LoadBalancing, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, MonitoringAndGraphiteAreFeatureGated)
{
   check(core::gatekeeper::Graphite, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
   check(core::gatekeeper::Monitoring, {
      LicenseFeaturePair(activation::RSPLegacy, true),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, true),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, OffHostExecutionIsFeatureGated)
{
   check(core::gatekeeper::OffHostExecution, {
      LicenseFeaturePair(activation::RSPLegacy, false),
      LicenseFeaturePair(activation::Basic, false),
      LicenseFeaturePair(activation::Enhanced, false),
      LicenseFeaturePair(activation::Advanced, true)
   });
}

TEST(GatekeeperTest, EmptyRpcRequestsGenerateErrors)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   req.setBody("");
   handleIsFeatureAllowed(req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);
}

TEST(GatekeeperTest, MalformedRpcRequestsGenerateErrors)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   json::Array params;
   json::Object kwparams;

   // Wrong number of parameters.
   req.setBody(rpcRequest.toJsonObject().write());
   handleIsFeatureAllowed(req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   LOG_DEBUG_MESSAGE("message is: " + object["message"].getString());
   EXPECT_TRUE(object["message"].getString().find("Error occurred while executing method") != std::string::npos);

   // Wrong type for a parameter.
   params.push_back(1); // Not a string.
   rpcRequest.params = params;
   req.setBody(rpcRequest.toJsonObject().write());
   handleIsFeatureAllowed(req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["message"].getString().find("Error occurred while executing method") != std::string::npos);
}

} // namespace tests
} // namespace gatekeeper
} // namespace server
} // namespace rstudio