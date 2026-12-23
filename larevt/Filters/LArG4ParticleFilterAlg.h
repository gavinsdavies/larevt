////////////////////////////////////////////////////////////////////////
//
// LArG4ParticleFilterAlg
//
// The event selection of the LArG4ParticleFilter module, without framework
// code: decide whether a collection of simb::MCParticles contains the
// 'interesting' particles that the configuration describes.
//
// Extracted from LArG4ParticleFilter_module.cc (author: Dom Brailsford).
//
////////////////////////////////////////////////////////////////////////
#ifndef LAREVT_FILTERS_LARG4PARTICLEFILTERALG_H
#define LAREVT_FILTERS_LARG4PARTICLEFILTERALG_H

// LArSoft
#include "larcorealg/Geometry/GeometryCore.h"
#include "nusimdata/SimulationBase/MCParticle.h"

// ROOT
#include "TVector3.h"

// C++
#include <string>
#include <vector>

namespace filt::larg4particlefilter {

  // What the selection reads. Element i of every vector describes interesting particle i, so all
  // the vectors must have the same size. The functions below rely on that and on the listed
  // values; the caller checks them (the art module does so in its constructor).
  struct Config {
    std::vector<int> fInterestingPDGs;           // 0: any PDG code
    std::vector<int> fIsPrimary;                 // -1: not checked, 0: not primary, 1: primary
    std::vector<double> fParticleMinMomentum;    // GeV; not checked unless above 0
    std::vector<double> fParticleMaxMomentum;    // GeV; not checked unless above 0
    std::vector<int> fStartInTPC;                // 0: not checked, 1: in a TPC, 2: not in a TPC
    std::vector<int> fStopInTPC;                 // 0: not checked, 1: in a TPC, 2: not in a TPC
    std::vector<double> fParticleMinTPCLength;   // cm; not checked if below 0
    std::vector<std::string> fCreationProcesses; // empty string: not checked
    std::vector<std::string> fEndProcesses;      // empty string: not checked
    bool fRequireAllInterestingParticles;        // false: one interesting particle is enough
  };

  // The event decision: true if the event contains the interesting particles
  bool SelectEvent(Config const& cfg,
                   std::vector<simb::MCParticle> const& particles,
                   geo::GeometryCore const& geom);

  // Whether a particle meets every requirement of interesting particle number index
  bool IsInterestingParticle(Config const& cfg,
                             simb::MCParticle const& particle,
                             const unsigned int index,
                             geo::GeometryCore const& geom);

  // The individual requirements, in the order in which they are checked
  bool PDGCheck(Config const& cfg, simb::MCParticle const& particle, const unsigned int index);
  bool IsPrimaryCheck(Config const& cfg,
                      simb::MCParticle const& particle,
                      const unsigned int index);
  bool CreationProcessCheck(Config const& cfg,
                            simb::MCParticle const& particle,
                            const unsigned int index);
  bool EndProcessCheck(Config const& cfg,
                       simb::MCParticle const& particle,
                       const unsigned int index);
  bool MinMomentumCheck(Config const& cfg,
                        simb::MCParticle const& particle,
                        const unsigned int index);
  bool MaxMomentumCheck(Config const& cfg,
                        simb::MCParticle const& particle,
                        const unsigned int index);
  bool StartInTPCCheck(Config const& cfg,
                       simb::MCParticle const& particle,
                       const unsigned int index,
                       geo::GeometryCore const& geom);
  bool StopInTPCCheck(Config const& cfg,
                      simb::MCParticle const& particle,
                      const unsigned int index,
                      geo::GeometryCore const& geom);
  bool TPCTrajLengthCheck(Config const& cfg,
                          simb::MCParticle const& particle,
                          const unsigned int index,
                          geo::GeometryCore const& geom);

  // Sum of the distances between consecutive positions
  double CalculateLength(const std::vector<TVector3>& position_segment);

  // Throws if index is beyond the size of any of the configuration vectors
  void VerifyElementRequest(Config const& cfg, const unsigned int index);

} // namespace filt::larg4particlefilter

#endif // LAREVT_FILTERS_LARG4PARTICLEFILTERALG_H
