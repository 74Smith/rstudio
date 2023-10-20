
#include <tests/TestThat.hpp>
#include "core/activation/Activation.hpp"
#include <core/gatekeeper/Gatekeeper.hpp>

namespace rstudio {
namespace core {
namespace gatekeeper {
namespace tests {

class MockLicenseImpl : public LicenseInterface
{
 public:
   MockLicenseImpl(activation::LicenseEdition edition) : m_edition(edition) {}
   ~MockLicenseImpl() override {}

   activation::LicenseEdition getLicenseEdition() override
   {
      return m_edition;
   }

 private:
   activation::LicenseEdition m_edition;
};

class MockGatekeeper : public Gatekeeper
{
 public:
   MockGatekeeper(activation::LicenseEdition edition)
     : Gatekeeper()
   {
      m_license = std::unique_ptr<MockLicenseImpl>(new MockLicenseImpl(edition));
   }
   ~MockGatekeeper() override {}

   void setLicenseEdition(activation::LicenseEdition edition)
   {
      m_license = std::unique_ptr<MockLicenseImpl>(new MockLicenseImpl(edition));
   }

   activation::LicenseEdition getLicenseEdition()
   {
      return m_license->getLicenseEdition();
   }
};

struct LicenseFeaturePair
{
   LicenseFeaturePair(activation::LicenseEdition e, bool isAllowed)
     : e(e),
       isAllowed(isAllowed)
   {}

   activation::LicenseEdition e;
   bool isAllowed;
};

// Use a global here to avoid constant re-allocating new instances
MockGatekeeper gk(activation::Basic);

/**
 * Check feature/license pairs. We throw a message on failure to provide context on
 * test mismatch failures.
 */
void check(activation::EditionFeature feature, std::vector<LicenseFeaturePair> pairs)
{
   for (auto const& p : pairs)
   {

      REQUIRE_NOTHROW([&]()
      {
         gk.setLicenseEdition(p.e);
         if (gk.isFeatureAllowed(feature, false) == p.isAllowed)
            return;

         throw std::runtime_error(
             gk.getLicenseEditionFeatureString(feature) + " check mismatch for license " +
             activation::getLicenseEditionString(p.e) +
             ". Expected: " + std::to_string(p.isAllowed) +
             " Got: " + std::to_string(!p.isAllowed));
      }());
   }
}

test_context("MockGateKeeper Check")
{
   test_that("Can set/get license edition")
   {
      MockGatekeeper gk(activation::RSPLegacy);
      expect_true(gk.getLicenseEdition() == activation::RSPLegacy);
      expect_false(gk.getLicenseEdition() == activation::Basic);
      expect_false(gk.getLicenseEdition() == activation::Standard);
      expect_false(gk.getLicenseEdition() == activation::Advanced);

      gk.setLicenseEdition(activation::Basic);
      expect_true(gk.getLicenseEdition() == activation::Basic);

      gk.setLicenseEdition(activation::Standard);
      expect_true(gk.getLicenseEdition() == activation::Standard);

      gk.setLicenseEdition(activation::Advanced);
      expect_true(gk.getLicenseEdition() == activation::Advanced);
   }
}

using namespace activation;

test_context("Feature Gating")
{
   test_that("Auditing is Feature Gated")
   {
      check(Auditing, {
         LicenseFeaturePair(RSPLegacy, false),
         LicenseFeaturePair(Basic, false),
         LicenseFeaturePair(Standard, true),
         LicenseFeaturePair(Advanced, true)
      });
      check(Auditing_RConsole, {
         LicenseFeaturePair(RSPLegacy, false),
         LicenseFeaturePair(Basic, false),
         LicenseFeaturePair(Standard, true),
         LicenseFeaturePair(Advanced, true)
      });
      check(Auditing_RSessions, {
         LicenseFeaturePair(RSPLegacy, false),
         LicenseFeaturePair(Basic, false),
         LicenseFeaturePair(Standard, true),
         LicenseFeaturePair(Advanced, true)
      });
   }

   test_that("Load Balancing is Feature Gated")
   {
      check(LoadBalancing, {
         LicenseFeaturePair(RSPLegacy, true),
         LicenseFeaturePair(Basic, false),
         LicenseFeaturePair(Standard, true),
         LicenseFeaturePair(Advanced, true)
      });
   }

   test_that("Monitoring and Graphite is Feature Gated")
   {
      check(Graphite, {
         LicenseFeaturePair(RSPLegacy, false),
         LicenseFeaturePair(Basic, false),
         LicenseFeaturePair(Standard, true),
         LicenseFeaturePair(Advanced, true)
      });
      check(Monitoring, {
         LicenseFeaturePair(RSPLegacy, false),
         LicenseFeaturePair(Basic, false),
         LicenseFeaturePair(Standard, true),
         LicenseFeaturePair(Advanced, true)
      });
   }
}

} // namespace tests
} // namespace gatekeeper
} // namespace core
} // namespace rstudio
