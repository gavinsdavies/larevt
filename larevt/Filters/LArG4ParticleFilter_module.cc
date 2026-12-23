// Author: Dom Brailsford
// An ART filter that selects events which contain 'interesting' simb::MCParticles.  Interesting is
// user-defined. The filter parameters are FHICL configurable but can select based on, momentum,
// particle flavour, creation and end process, TPC trajectory length and whether the particle
// stops/starts in the TPC. The user can ask for events which contain multiple types of interesting
// particles, each with their own requirements.
//
// The selection itself is in LArG4ParticleFilterAlg. This module reads and checks the
// configuration, gets the particles and the geometry, and returns the decision to art.
//
// 12/09/2026 : J. Shen <jierans@sas.upenn.edu> - Add option for filtering based on creation and
//              end process of the particle.

// ART
#include "art/Framework/Core/EDFilter.h"
#include "art/Framework/Core/ModuleMacros.h"
#include "art/Framework/Principal/Event.h"
#include "art/Framework/Services/Registry/ServiceHandle.h"
#include "canvas/Utilities/Exception.h"
#include "fhiclcpp/ParameterSet.h"

// LArSoft
#include "larcore/Geometry/Geometry.h"
#include "larevt/Filters/LArG4ParticleFilterAlg.h"
#include "nusimdata/SimulationBase/MCParticle.h"

// C++
#include <ostream>
#include <string>
#include <vector>

namespace filt {

  namespace {
    // The order of the lookups decides which missing parameter is reported first
    larg4particlefilter::Config MakeConfig(fhicl::ParameterSet const& pset)
    {
      larg4particlefilter::Config cfg;
      cfg.fInterestingPDGs = pset.get<std::vector<int>>("InterestingPDGs");
      cfg.fIsPrimary = pset.get<std::vector<int>>("IsPrimary");
      cfg.fParticleMinMomentum = pset.get<std::vector<double>>("ParticleMinMomentum");
      cfg.fParticleMaxMomentum = pset.get<std::vector<double>>("ParticleMaxMomentum");
      cfg.fStartInTPC = pset.get<std::vector<int>>("StartInTPC");
      cfg.fStopInTPC = pset.get<std::vector<int>>("StopInTPC");
      cfg.fParticleMinTPCLength = pset.get<std::vector<double>>("ParticleMinTPCLength");
      cfg.fCreationProcesses = pset.get<std::vector<std::string>>(
        "CreationProcesses", std::vector<std::string>(cfg.fInterestingPDGs.size()));
      cfg.fEndProcesses = pset.get<std::vector<std::string>>(
        "EndProcesses", std::vector<std::string>(cfg.fInterestingPDGs.size()));
      cfg.fRequireAllInterestingParticles = pset.get<bool>("RequireAllInterestingParticles");
      return cfg;
    }
  }

  class LArG4ParticleFilter : public art::EDFilter {
  public:
    explicit LArG4ParticleFilter(fhicl::ParameterSet const& pset);
    virtual bool filter(art::Event& e);

  private:
    void VerifyDataMembers() const;

    // First member: the geometry service is created before any parameter is read
    art::ServiceHandle<geo::Geometry const> fGeom;

    const std::string fLArG4ModuleLabel;
    const larg4particlefilter::Config fCfg;
  };

  LArG4ParticleFilter::LArG4ParticleFilter::LArG4ParticleFilter(fhicl::ParameterSet const& pset)
    : EDFilter{pset}
    , fLArG4ModuleLabel(pset.get<std::string>("LArG4ModuleLabel"))
    , fCfg(MakeConfig(pset))
  {
    VerifyDataMembers();
  }

  bool LArG4ParticleFilter::filter(art::Event& e)
  {
    // Get the vector of particles
    auto const& particles = e.getProduct<std::vector<simb::MCParticle>>(fLArG4ModuleLabel);

    return larg4particlefilter::SelectEvent(fCfg, particles, *fGeom);
  }

  void LArG4ParticleFilter::VerifyDataMembers() const
  {
    if (fCfg.fInterestingPDGs.size() != fCfg.fIsPrimary.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and IsPrimary FCL vectors are different sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fParticleMinMomentum.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and ParticleMinMomentum FCL vectors are different "
           "sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fParticleMaxMomentum.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and ParticleMaxMomentum FCL vectors are different "
           "sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fStartInTPC.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and StartInTPC FCL vectors are different sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fStopInTPC.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and StopInTPC FCL vectors are different sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fParticleMinTPCLength.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and ParticleMinTPCLength FCL vectors are different "
           "sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fCreationProcesses.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and CreationProcesses FCL vectors are different sizes\n";
    if (fCfg.fInterestingPDGs.size() != fCfg.fEndProcesses.size())
      throw art::Exception(art::errors::Configuration)
        << "Config error: InterestingPDGs and EndProcesses FCL vectors are different sizes\n";

    for (unsigned int iIsPrimary = 0; iIsPrimary < fCfg.fIsPrimary.size(); iIsPrimary++)
      if (!(-1 == fCfg.fIsPrimary[iIsPrimary] || 0 == fCfg.fIsPrimary[iIsPrimary] ||
            1 == fCfg.fIsPrimary[iIsPrimary]))
        throw art::Exception(art::errors::Configuration)
          << "Config error: Element " << iIsPrimary << " of the IsPrimary vector equals "
          << fCfg.fIsPrimary[iIsPrimary]
          << ".  Valid options are -1 (not set), 0 (not primary) or 1 (is primary)" << std::endl;

    for (unsigned int iStartInTPC = 0; iStartInTPC < fCfg.fStartInTPC.size(); iStartInTPC++)
      if (!(0 == fCfg.fStartInTPC[iStartInTPC] || 1 == fCfg.fStartInTPC[iStartInTPC] ||
            2 == fCfg.fStartInTPC[iStartInTPC]))
        throw art::Exception(art::errors::Configuration)
          << "Config error: Element " << iStartInTPC << " of the StartInTPC vector equals "
          << fCfg.fStartInTPC[iStartInTPC]
          << ".  Valid options are 0 (not set), 1 (start in TPC) or 2 (do not start in TPC)"
          << std::endl;

    for (unsigned int iStopInTPC = 0; iStopInTPC < fCfg.fStopInTPC.size(); iStopInTPC++)
      if (!(0 == fCfg.fStopInTPC[iStopInTPC] || 1 == fCfg.fStopInTPC[iStopInTPC] ||
            2 == fCfg.fStopInTPC[iStopInTPC]))
        throw art::Exception(art::errors::Configuration)
          << "Config error: Element " << iStopInTPC << " of the StopInTPC vector equals "
          << fCfg.fStopInTPC[iStopInTPC]
          << ".  Valid options are 0 (not set), 1 (stop in TPC) or 2 (do not stop in TPC)"
          << std::endl;

    return;
  }
  DEFINE_ART_MODULE(LArG4ParticleFilter)
}
