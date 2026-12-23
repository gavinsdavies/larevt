////////////////////////////////////////////////////////////////////////
//
// Characterization tests for LArG4ParticleFilterAlg.
//
// The expected values are traced from the module before the extraction,
// larevt/Filters/LArG4ParticleFilter_module.cc at v11_00_02. "Original Lnnn"
// is a line of that file. For every path tested, the extracted function has the
// same expressions as the original.
//
// Only the functions that take no geometry are tested here. SelectEvent,
// IsInterestingParticle, StartInTPCCheck, StopInTPCCheck and TPCTrajLengthCheck
// need a geo::GeometryCore, which cannot be built without a detector
// description.
//
////////////////////////////////////////////////////////////////////////

#define BOOST_TEST_MODULE (LArG4ParticleFilterAlg_test)
#include "boost/test/unit_test.hpp"

#include "larevt/Filters/LArG4ParticleFilterAlg.h"

#include "cetlib_except/exception.h"
#include "nusimdata/SimulationBase/MCParticle.h"

#include "TLorentzVector.h"
#include "TVector3.h"

#include <cstddef>
#include <string>
#include <vector>

namespace alg = filt::larg4particlefilter;

namespace {

  // A configuration for n interesting particles with every requirement switched off. Config has
  // no default member values, and all nine vectors must have the same size.
  alg::Config makeConfig(std::size_t const n)
  {
    alg::Config cfg{};
    cfg.fInterestingPDGs.assign(n, 0);
    cfg.fIsPrimary.assign(n, -1);
    cfg.fParticleMinMomentum.assign(n, 0.);
    cfg.fParticleMaxMomentum.assign(n, 0.);
    cfg.fStartInTPC.assign(n, 0);
    cfg.fStopInTPC.assign(n, 0);
    cfg.fParticleMinTPCLength.assign(n, -1.);
    cfg.fCreationProcesses.assign(n, "");
    cfg.fEndProcesses.assign(n, "");
    cfg.fRequireAllInterestingParticles = false;
    return cfg;
  }

  // The checks tested here read PdgCode, Mother, Process, EndProcess and the momentum of the
  // first trajectory point. The track ID is fixed. The mass is given so that the constructor
  // does not look it up in the PDG table. The particle has no trajectory points.
  simb::MCParticle makeParticle(int const pdg,
                                int const mother = -1,
                                std::string const& process = "primary",
                                std::string const& endProcess = "")
  {
    simb::MCParticle particle(1, pdg, process, mother, 0.);
    particle.SetEndProcess(endProcess);
    return particle;
  }

  // Append a trajectory point with the given momentum. The position is not read by these tests.
  void addMomentum(simb::MCParticle& particle,
                   double const px,
                   double const py,
                   double const pz,
                   double const e)
  {
    particle.AddTrajectoryPoint(TLorentzVector(0., 0., 0., 0.), TLorentzVector(px, py, pz, e));
  }

  // VerifyElementRequest must throw category InvalidNumber with this text in the message
  void checkBoundsError(alg::Config const& cfg, unsigned int const index, std::string const& text)
  {
    auto const matches = [&text](cet::exception const& e) {
      return e.category() == "InvalidNumber" &&
             std::string(e.what()).find(text) != std::string::npos;
    };
    BOOST_CHECK_EXCEPTION(alg::VerifyElementRequest(cfg, index), cet::exception, matches);
  }

} // namespace

// ----------------------------------------------------------------------------
// PDGCheck

BOOST_AUTO_TEST_CASE(pdg_zero_accepts_any_code)
{
  auto const cfg = makeConfig(1); // PDG 0

  // Original L154-155: a configured code of 0 returns true before the particle is read
  BOOST_TEST(alg::PDGCheck(cfg, makeParticle(13), 0u));
  BOOST_TEST(alg::PDGCheck(cfg, makeParticle(-11), 0u));
  BOOST_TEST(alg::PDGCheck(cfg, makeParticle(1000180400), 0u));
}

BOOST_AUTO_TEST_CASE(pdg_requires_exact_signed_code)
{
  auto cfg = makeConfig(1);
  cfg.fInterestingPDGs = {11};

  // Original L156-157: false only if PdgCode() differs; the antiparticle differs
  BOOST_TEST(alg::PDGCheck(cfg, makeParticle(11), 0u));
  BOOST_TEST(!alg::PDGCheck(cfg, makeParticle(-11), 0u));
  BOOST_TEST(!alg::PDGCheck(cfg, makeParticle(13), 0u));
}

// ----------------------------------------------------------------------------
// IsPrimaryCheck

BOOST_AUTO_TEST_CASE(is_primary_minus_one_is_not_checked)
{
  auto const cfg = makeConfig(1); // IsPrimary -1

  // Original L164: -1 returns true whatever the mother is
  BOOST_TEST(alg::IsPrimaryCheck(cfg, makeParticle(11, -1), 0u));
  BOOST_TEST(alg::IsPrimaryCheck(cfg, makeParticle(11, 0), 0u));
  BOOST_TEST(alg::IsPrimaryCheck(cfg, makeParticle(11, 5), 0u));
}

BOOST_AUTO_TEST_CASE(is_primary_one_requires_primary)
{
  auto cfg = makeConfig(1);
  cfg.fIsPrimary = {1};

  // Original L165-167: status is false for Mother() > 0, else true, and must equal 1
  BOOST_TEST(alg::IsPrimaryCheck(cfg, makeParticle(11, -1), 0u));
  BOOST_TEST(!alg::IsPrimaryCheck(cfg, makeParticle(11, 1), 0u));
  BOOST_TEST(!alg::IsPrimaryCheck(cfg, makeParticle(11, 7), 0u));
}

BOOST_AUTO_TEST_CASE(is_primary_zero_requires_secondary)
{
  auto cfg = makeConfig(1);
  cfg.fIsPrimary = {0};

  // Original L165-167: the status must equal 0, so only Mother() > 0 passes
  BOOST_TEST(!alg::IsPrimaryCheck(cfg, makeParticle(11, -1), 0u));
  BOOST_TEST(alg::IsPrimaryCheck(cfg, makeParticle(11, 1), 0u));
  BOOST_TEST(alg::IsPrimaryCheck(cfg, makeParticle(11, 7), 0u));
}

BOOST_AUTO_TEST_CASE(nonpositive_mother_counts_as_primary_issue3)
{
  auto wantPrimary = makeConfig(1);
  wantPrimary.fIsPrimary = {1};
  auto wantSecondary = makeConfig(1);
  wantSecondary.fIsPrimary = {0};

  // Original L165: "Mother() > 0 ? false : true", so 0, any negative value and the
  // uninitialized marker are all primary
  for (int const mother : {0, -1, -5, simb::MCParticle::s_uninitialized}) {
    BOOST_TEST_CONTEXT("mother " << mother)
    {
      BOOST_TEST(alg::IsPrimaryCheck(wantPrimary, makeParticle(11, mother), 0u));
      BOOST_TEST(!alg::IsPrimaryCheck(wantSecondary, makeParticle(11, mother), 0u));
    }
  }
}

BOOST_AUTO_TEST_CASE(is_primary_value_outside_set_rejects_every_particle_quirk)
{
  // The module's constructor rejects this value (original L363-368); a direct caller can set it
  auto cfg = makeConfig(1);
  cfg.fIsPrimary = {2};

  // Original L164: 2 is not -1. L165-166: the bool status is 0 or 1, never 2, so false
  BOOST_TEST(!alg::IsPrimaryCheck(cfg, makeParticle(11, -1), 0u));
  BOOST_TEST(!alg::IsPrimaryCheck(cfg, makeParticle(11, 1), 0u));
}

// ----------------------------------------------------------------------------
// CreationProcessCheck and EndProcessCheck

BOOST_AUTO_TEST_CASE(empty_creation_process_is_not_checked)
{
  auto const cfg = makeConfig(1); // empty string

  // Original L174: an empty configured string returns true
  BOOST_TEST(alg::CreationProcessCheck(cfg, makeParticle(11, -1, "primary"), 0u));
  BOOST_TEST(alg::CreationProcessCheck(cfg, makeParticle(11, 1, "nCapture"), 0u));
  BOOST_TEST(alg::CreationProcessCheck(cfg, makeParticle(11, 1, ""), 0u));
}

BOOST_AUTO_TEST_CASE(creation_process_must_match_exactly)
{
  auto cfg = makeConfig(1);
  cfg.fCreationProcesses = {"nCapture"};
  cfg.fEndProcesses = {"neutronInelastic"};

  // Original L175: Process() == the CreationProcesses element; EndProcess() is not read
  BOOST_TEST(alg::CreationProcessCheck(cfg, makeParticle(11, 1, "nCapture", "other"), 0u));
  BOOST_TEST(!alg::CreationProcessCheck(cfg, makeParticle(11, 1, "ncapture"), 0u));
  BOOST_TEST(!alg::CreationProcessCheck(cfg, makeParticle(11, 1, "nCaptureX"), 0u));
  BOOST_TEST(!alg::CreationProcessCheck(cfg, makeParticle(11, 1, "nCap"), 0u));
  BOOST_TEST(!alg::CreationProcessCheck(cfg, makeParticle(11, 1, ""), 0u));
  BOOST_TEST(
    !alg::CreationProcessCheck(cfg, makeParticle(11, 1, "neutronInelastic", "nCapture"), 0u));
}

BOOST_AUTO_TEST_CASE(empty_end_process_is_not_checked)
{
  auto const cfg = makeConfig(1); // empty string

  // Original L182: an empty configured string returns true
  BOOST_TEST(alg::EndProcessCheck(cfg, makeParticle(11, -1, "primary", ""), 0u));
  BOOST_TEST(alg::EndProcessCheck(cfg, makeParticle(11, -1, "primary", "nCapture"), 0u));
}

BOOST_AUTO_TEST_CASE(end_process_must_match_exactly)
{
  auto cfg = makeConfig(1);
  cfg.fCreationProcesses = {"nCapture"};
  cfg.fEndProcesses = {"neutronInelastic"};

  // Original L183: EndProcess() == the EndProcesses element; Process() is not read
  BOOST_TEST(
    alg::EndProcessCheck(cfg, makeParticle(2112, 1, "other", "neutronInelastic"), 0u));
  BOOST_TEST(
    !alg::EndProcessCheck(cfg, makeParticle(2112, 1, "other", "neutroninelastic"), 0u));
  BOOST_TEST(!alg::EndProcessCheck(cfg, makeParticle(2112, 1, "other", ""), 0u));
  BOOST_TEST(
    !alg::EndProcessCheck(cfg, makeParticle(2112, 1, "neutronInelastic", "nCapture"), 0u));
}

// ----------------------------------------------------------------------------
// MinMomentumCheck and MaxMomentumCheck

BOOST_AUTO_TEST_CASE(min_momentum_not_above_zero_is_off_issue4)
{
  auto slow = makeParticle(11);
  addMomentum(slow, 0., 0., 0., 1.);
  auto const noPoints = makeParticle(11);

  for (double const limit : {0., -1.}) {
    BOOST_TEST_CONTEXT("limit " << limit)
    {
      auto cfg = makeConfig(1);
      cfg.fParticleMinMomentum = {limit};

      // Original L189: "limit > 0" is false, so && stops before Momentum(0) on L190 and L192
      // returns true, even for a particle with no trajectory points
      BOOST_TEST(alg::MinMomentumCheck(cfg, slow, 0u));
      BOOST_TEST(alg::MinMomentumCheck(cfg, noPoints, 0u));
    }
  }
}

BOOST_AUTO_TEST_CASE(min_momentum_equal_to_limit_passes)
{
  auto particle = makeParticle(11);
  addMomentum(particle, 3., 4., 0., 6.); // |p| = 5 exactly
  auto cfg = makeConfig(1);

  // Original L189-192: false only if |p| < limit
  cfg.fParticleMinMomentum = {4.5};
  BOOST_TEST(alg::MinMomentumCheck(cfg, particle, 0u));
  cfg.fParticleMinMomentum = {5.};
  BOOST_TEST(alg::MinMomentumCheck(cfg, particle, 0u));
  cfg.fParticleMinMomentum = {5.5};
  BOOST_TEST(!alg::MinMomentumCheck(cfg, particle, 0u));
}

BOOST_AUTO_TEST_CASE(max_momentum_not_above_zero_is_off_issue4)
{
  auto fast = makeParticle(11);
  addMomentum(fast, 1000., 0., 0., 1001.);
  auto const noPoints = makeParticle(11);

  for (double const limit : {0., -1.}) {
    BOOST_TEST_CONTEXT("limit " << limit)
    {
      auto cfg = makeConfig(1);
      cfg.fParticleMaxMomentum = {limit};

      // Original L198: "limit > 0" is false, so && stops before Momentum(0) on L199 and L201
      // returns true, even for a particle with no trajectory points
      BOOST_TEST(alg::MaxMomentumCheck(cfg, fast, 0u));
      BOOST_TEST(alg::MaxMomentumCheck(cfg, noPoints, 0u));
    }
  }
}

BOOST_AUTO_TEST_CASE(max_momentum_equal_to_limit_passes)
{
  auto particle = makeParticle(11);
  addMomentum(particle, 3., 4., 0., 6.); // |p| = 5 exactly
  auto cfg = makeConfig(1);

  // Original L198-201: false only if |p| > limit
  cfg.fParticleMaxMomentum = {5.5};
  BOOST_TEST(alg::MaxMomentumCheck(cfg, particle, 0u));
  cfg.fParticleMaxMomentum = {5.};
  BOOST_TEST(alg::MaxMomentumCheck(cfg, particle, 0u));
  cfg.fParticleMaxMomentum = {4.5};
  BOOST_TEST(!alg::MaxMomentumCheck(cfg, particle, 0u));
}

BOOST_AUTO_TEST_CASE(momentum_limits_use_first_point)
{
  auto particle = makeParticle(11);
  addMomentum(particle, 3., 4., 0., 6.);     // |p| = 5
  addMomentum(particle, 100., 0., 0., 101.); // |p| = 100
  auto cfg = makeConfig(1);
  cfg.fParticleMinMomentum = {10.};
  cfg.fParticleMaxMomentum = {10.};

  // Original L190 and L199: Momentum(0). 5 < 10 fails the minimum; 5 > 10 is false
  BOOST_TEST(!alg::MinMomentumCheck(cfg, particle, 0u));
  BOOST_TEST(alg::MaxMomentumCheck(cfg, particle, 0u));
}

BOOST_AUTO_TEST_CASE(momentum_limits_use_three_momentum_magnitude)
{
  auto particle = makeParticle(11);
  addMomentum(particle, 2., 3., 6., 100.); // |p| = 7 exactly, energy 100
  auto cfg = makeConfig(1);

  // Original L190 and L199: Vect().Mag(), which includes pz and ignores the energy
  cfg.fParticleMinMomentum = {7.};
  cfg.fParticleMaxMomentum = {7.};
  BOOST_TEST(alg::MinMomentumCheck(cfg, particle, 0u));
  BOOST_TEST(alg::MaxMomentumCheck(cfg, particle, 0u));

  cfg.fParticleMinMomentum = {7.5};
  cfg.fParticleMaxMomentum = {6.5};
  BOOST_TEST(!alg::MinMomentumCheck(cfg, particle, 0u));
  BOOST_TEST(!alg::MaxMomentumCheck(cfg, particle, 0u));
}

// ----------------------------------------------------------------------------
// The index argument

BOOST_AUTO_TEST_CASE(checks_read_the_element_at_index)
{
  // Element 0 rejects the particle below in every check; element 1 accepts it
  auto cfg = makeConfig(2);
  cfg.fInterestingPDGs = {13, 11};
  cfg.fIsPrimary = {0, 1};
  cfg.fParticleMinMomentum = {10., 1.};
  cfg.fParticleMaxMomentum = {1., 10.};
  cfg.fCreationProcesses = {"nCapture", "primary"};
  cfg.fEndProcesses = {"Decay", "eIoni"};

  auto particle = makeParticle(11, -1, "primary", "eIoni");
  addMomentum(particle, 3., 4., 0., 6.); // |p| = 5

  // Original L154, L163, L173, L181, L189-190, L198-199: each reads element [index]
  BOOST_TEST(!alg::PDGCheck(cfg, particle, 0u));
  BOOST_TEST(alg::PDGCheck(cfg, particle, 1u));
  BOOST_TEST(!alg::IsPrimaryCheck(cfg, particle, 0u));
  BOOST_TEST(alg::IsPrimaryCheck(cfg, particle, 1u));
  BOOST_TEST(!alg::CreationProcessCheck(cfg, particle, 0u));
  BOOST_TEST(alg::CreationProcessCheck(cfg, particle, 1u));
  BOOST_TEST(!alg::EndProcessCheck(cfg, particle, 0u));
  BOOST_TEST(alg::EndProcessCheck(cfg, particle, 1u));
  BOOST_TEST(!alg::MinMomentumCheck(cfg, particle, 0u));
  BOOST_TEST(alg::MinMomentumCheck(cfg, particle, 1u));
  BOOST_TEST(!alg::MaxMomentumCheck(cfg, particle, 0u));
  BOOST_TEST(alg::MaxMomentumCheck(cfg, particle, 1u));
}

// ----------------------------------------------------------------------------
// CalculateLength

BOOST_AUTO_TEST_CASE(length_of_fewer_than_two_points_is_zero)
{
  // Original L318 and L321: length starts at 0 and is returned for size() <= 1
  BOOST_TEST(alg::CalculateLength(std::vector<TVector3>{}) == 0.);
  BOOST_TEST(alg::CalculateLength(std::vector<TVector3>{TVector3(1., 2., 3.)}) == 0.);
}

BOOST_AUTO_TEST_CASE(length_sums_consecutive_distances)
{
  std::vector<TVector3> const points{
    TVector3(0., 0., 0.), TVector3(3., 4., 0.), TVector3(3., 4., 12.)};

  // Original L325-327: 5 + 12 = 17, not the end-to-end distance 13. Every step is exact in
  // double, so no tolerance is needed
  BOOST_TEST(alg::CalculateLength(points) == 17.);
}

BOOST_AUTO_TEST_CASE(length_follows_point_order)
{
  TVector3 const a(0., 0., 0.);
  TVector3 const b(10., 0., 0.);

  // Original L325-326: neighbours in the given order; no sorting. a-b-a is 10 + 10,
  // a-a-b is 0 + 10. Exact in double
  BOOST_TEST(alg::CalculateLength(std::vector<TVector3>{a, b, a}) == 20.);
  BOOST_TEST(alg::CalculateLength(std::vector<TVector3>{a, a, b}) == 10.);
}

// ----------------------------------------------------------------------------
// VerifyElementRequest

BOOST_AUTO_TEST_CASE(element_request_below_size_does_not_throw)
{
  auto const cfg = makeConfig(2);

  // Original L393-430: no "index > size()" is true, so the function returns
  BOOST_CHECK_NO_THROW(alg::VerifyElementRequest(cfg, 0u));
  BOOST_CHECK_NO_THROW(alg::VerifyElementRequest(cfg, 1u));
}

BOOST_AUTO_TEST_CASE(element_request_equal_to_size_does_not_throw_issue1)
{
  // Only VerifyElementRequest is called: no element is read with these indices

  // Original L393-426: the tests are ">", so index == size() passes all nine
  BOOST_CHECK_NO_THROW(alg::VerifyElementRequest(makeConfig(1), 1u));
  BOOST_CHECK_NO_THROW(alg::VerifyElementRequest(makeConfig(0), 0u));

  // Original L422: 0 > 0 is false, so an empty CreationProcesses is not reported for index 0
  auto cfg = makeConfig(1);
  cfg.fCreationProcesses.clear();
  BOOST_CHECK_NO_THROW(alg::VerifyElementRequest(cfg, 0u));
}

BOOST_AUTO_TEST_CASE(element_request_above_size_reports_first_short_vector_in_order)
{
  // All nine vectors start with size 1, so index 2 is above every size. Lengthening them one at
  // a time to 3 shows that each is tested, and in which order.
  auto cfg = makeConfig(1);

  // Original L393-396
  checkBoundsError(cfg, 2u, "Requested element 2 from InterestingPDGs vector which is size 1");
  cfg.fInterestingPDGs.resize(3);
  // Original L397-400
  checkBoundsError(cfg, 2u, "Requested element 2 from IsPrimary vector which is size 1");
  cfg.fIsPrimary.resize(3);
  // Original L401-404
  checkBoundsError(cfg, 2u, "Requested element 2 from ParticleMinMomentum vector which is size 1");
  cfg.fParticleMinMomentum.resize(3);
  // Original L405-408
  checkBoundsError(cfg, 2u, "Requested element 2 from ParticleMaxMomentum vector which is size 1");
  cfg.fParticleMaxMomentum.resize(3);
  // Original L409-412
  checkBoundsError(cfg, 2u, "Requested element 2 from StartInTPC vector which is size 1");
  cfg.fStartInTPC.resize(3);
  // Original L413-416
  checkBoundsError(cfg, 2u, "Requested element 2 from StopInTPC vector which is size 1");
  cfg.fStopInTPC.resize(3);
  // Original L417-421
  checkBoundsError(cfg, 2u, "Requested element 2 from ParticleMinTPCLength vector which is size 1");
  cfg.fParticleMinTPCLength.resize(3);
  // Original L422-425
  checkBoundsError(cfg, 2u, "Requested element 2 from CreationProcesses vector which is size 1");
  cfg.fCreationProcesses.resize(3);
  // Original L426-429
  checkBoundsError(cfg, 2u, "Requested element 2 from EndProcesses vector which is size 1");
  cfg.fEndProcesses.resize(3);
  // Original L430: nothing is short any more
  BOOST_CHECK_NO_THROW(alg::VerifyElementRequest(cfg, 2u));
}
