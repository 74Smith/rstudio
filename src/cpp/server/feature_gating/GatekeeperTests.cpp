
#include <tests/TestThat.hpp>
#include <core/activation/Activation.hpp>
#include <server/feature_gating/FeatureGating.hpp>
#include <server/feature_gating/Gatekeeper.hpp>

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
      m_license = std::unique_ptr<MockLicenseImpl>(new MockLicenseImpl(tier));
   }
   ~MockGatekeeper() override {}

   void setLicenseTier(activation::LicenseTier tier)
   {
      m_license = std::unique_ptr<MockLicenseImpl>(new MockLicenseImpl(tier));
   }

   activation::LicenseTier getLicenseTier()
   {
       return m_license->getLicenseTier();
   }
};

struct LicenseFeaturePair
{
   LicenseFeaturePair(activation::LicenseTier e, bool isAllowed)
     : e(e),
       isAllowed(isAllowed)
   {}

   activation::LicenseTier e;
   bool isAllowed;
};

// Use a global here to avoid constant re-allocating new instances
MockGatekeeper gk(activation::Basic);

/**
 * Check feature/license pairs. We throw a message on failure to provide context on
 * test mismatch failures.
 */
void check(gatekeeper::TierFeature feature, std::vector<LicenseFeaturePair> pairs)
{
   for (auto const& p : pairs)
   {

      REQUIRE_NOTHROW([&]()
      {
         gk.setLicenseTier(p.e);
         if (gk.isFeatureAllowed(feature, false) == p.isAllowed)
            return;

         throw std::runtime_error(
             gk.getLicenseTierFeatureString(feature) + " check mismatch for license " +
             activation::getLicenseTierString(p.e) +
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
   test_that("Auditing is Feature Gated")
   {
      check(gatekeeper::Auditing, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
      check(gatekeeper::Auditing_RConsole, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
      check(gatekeeper::Auditing_RSessions, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Load Balancing is Feature Gated")
   {
      check(gatekeeper::LoadBalancing, {
         LicenseFeaturePair(activation::RSPLegacy, true),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }

   test_that("Monitoring and Graphite is Feature Gated")
   {
      check(gatekeeper::Graphite, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
      check(gatekeeper::Monitoring, {
         LicenseFeaturePair(activation::RSPLegacy, false),
         LicenseFeaturePair(activation::Basic, false),
         LicenseFeaturePair(activation::Enhanced, true),
         LicenseFeaturePair(activation::Advanced, true)
      });
   }
}

} // namespace tests
} // namespace gatekeeper
} // namespace server
} // namespace rstudio
