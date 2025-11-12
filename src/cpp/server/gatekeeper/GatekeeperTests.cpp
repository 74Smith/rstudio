
#include <tests/TestThat.hpp>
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

      REQUIRE_NOTHROW([&]()
      {
         MockGatekeeper gk(p.t);
         if (gk.isFeatureAllowed(feature, false) == p.isAllowed)
            return;

         throw std::runtime_error(
             gk.getLicenseFeatureString(feature) + " check mismatch for license " +
                  activation::getLicenseTierString(p.t) +
             ". Expected: " + std::to_string(p.isAllowed) +
             " Got: " + std::to_string(!p.isAllowed));
      }());
   }
}

test_context("MockGateKeeper Check")
{
   test_that("Can set/get license tier")
   {
      MockGatekeeper gk(activation::RSPLegacy);
      expect_true(gk.getLicenseTier() == activation::RSPLegacy);
      expect_false(gk.getLicenseTier() == activation::Basic);
      expect_false(gk.getLicenseTier() == activation::Enhanced);
      expect_false(gk.getLicenseTier() == activation::Advanced);

      gk.setLicenseTier(activation::Basic);
      expect_true(gk.getLicenseTier() == activation::Basic);

      gk.setLicenseTier(activation::Enhanced);
      expect_true(gk.getLicenseTier() == activation::Enhanced);

      gk.setLicenseTier(activation::Advanced);
      expect_true(gk.getLicenseTier() == activation::Advanced);
   }
}

test_context("Feature Gating")
{
   test_that("License Enums Are Ordered")
   {
      expect_true(activation::RSPLegacy < activation::Basic);
      expect_true(activation::Basic < activation::Enhanced);
      expect_true(activation::Enhanced < activation::Advanced);
   }

   test_that("Auditing R Console is Feature Gated")
   {
      check(core::gatekeeper::Auditing_RConsole, {
         LicenseFeaturePair(activation::RSPLegacy, true),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Auditing R Sessions is Feature Gated")
   {
      check(core::gatekeeper::Auditing_RSessions, {
         LicenseFeaturePair(activation::RSPLegacy, true),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Audited Job is Feature Gated")
   {
      check(core::gatekeeper::Audited_Jobs, {
         LicenseFeaturePair(activation::RSPLegacy, true),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, false),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Delegated Credentials is Feature Gated")
   {
      check(core::gatekeeper::DelegatedCredentials, {
         LicenseFeaturePair(activation::RSPLegacy, true),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Databricks is Feature Gated")
   {
      check(core::gatekeeper::Databricks, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Load Balancing is Feature Gated")
   {
      check(core::gatekeeper::LoadBalancing, {
         LicenseFeaturePair(activation::RSPLegacy, true),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Monitoring and Graphite is Feature Gated")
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

   test_that("Off-Host Execution is Feature Gated")
   {
      check(core::gatekeeper::OffHostExecution, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, false),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Workbench API is Feature Gated")
   {
      check(core::gatekeeper::WorkbenchApi, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }
}

TEST_CASE("Feature Allowed RPC Handlers")
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   SECTION("Empty requests generate errors")
   {
      req.setBody("");
      handleIsFeatureAllowed(req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);
   }

   SECTION("Malformed requests generate errors")
   {
      json::Array params;
      json::Object kwparams;

      // Wrong number of parameters.
      req.setBody(rpcRequest.toJsonObject().write());
      handleIsFeatureAllowed(req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      LOG_DEBUG_MESSAGE("message is: " + object["message"].getString());
      CHECK(object["message"].getString().find("Error occurred while executing method") != std::string::npos);

      // Wrong type for a parameter.
      params.push_back(1); // Not a string.
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());
      handleIsFeatureAllowed(req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["message"].getString().find("Error occurred while executing method") != std::string::npos);
   }
}

} // namespace tests
} // namespace gatekeeper
} // namespace server
} // namespace rstudio
