////////////////////////////////////////////////////////////////////////
//
// LArG4ParticleFilterAlg: see the header.
//
// Extracted from LArG4ParticleFilter_module.cc (author: Dom Brailsford).
//
////////////////////////////////////////////////////////////////////////

#include "larevt/Filters/LArG4ParticleFilterAlg.h"

// PHLEX-TRANSITIONAL: exception type of VerifyElementRequest
#include "canvas/Utilities/Exception.h"

// LArSoft
#include "larcorealg/Geometry/geo_vectors_utils.h"
#include "larcoreobj/SimpleTypesAndConstants/geo_types.h"

// ROOT
#include "TLorentzVector.h"

namespace filt::larg4particlefilter {

  bool SelectEvent(Config const& cfg,
                   std::vector<simb::MCParticle> const& particles,
                   geo::GeometryCore const& geom)
  {
    // Which of the interesting particles have been found in this event
    std::vector<bool> foundInterestingParticles(cfg.fInterestingPDGs.size(), false);

    // Loop through the particles
    for (unsigned int part_i = 0; part_i < particles.size(); part_i++) {
      // Get the particle
      simb::MCParticle const& particle = particles[part_i];
      // Loop over the list of particles we want and compare it with the particle we are looking it
      for (unsigned int interest_i = 0; interest_i < cfg.fInterestingPDGs.size(); interest_i++) {
        if (IsInterestingParticle(cfg, particle, interest_i, geom)) {
          if (!cfg.fRequireAllInterestingParticles)
            return true; // If we only require at least one of the particles be found then we have
                         // already done our job
          foundInterestingParticles[interest_i] = true;
          bool foundThemAll = true;
          for (unsigned int found_i = 0; found_i < foundInterestingParticles.size(); found_i++) {
            if (foundInterestingParticles[found_i] == false) {
              foundThemAll = false;
              break;
            }
          }
          if (foundThemAll) { return true; }
        }
      }
    }
    // Assume that the event is not worth saving
    return false;
  }

  bool IsInterestingParticle(Config const& cfg,
                             simb::MCParticle const& particle,
                             const unsigned int index,
                             geo::GeometryCore const& geom)
  {
    VerifyElementRequest(cfg, index);
    // Run the checks
    if (!PDGCheck(cfg, particle, index)) return false;
    if (!IsPrimaryCheck(cfg, particle, index)) return false;
    if (!CreationProcessCheck(cfg, particle, index)) return false;
    if (!EndProcessCheck(cfg, particle, index)) return false;
    if (!MinMomentumCheck(cfg, particle, index)) return false;
    if (!MaxMomentumCheck(cfg, particle, index)) return false;
    if (!StartInTPCCheck(cfg, particle, index, geom)) return false;
    if (!StopInTPCCheck(cfg, particle, index, geom)) return false;
    if (!TPCTrajLengthCheck(cfg, particle, index, geom)) return false;

    return true;
  }

  bool PDGCheck(Config const& cfg, simb::MCParticle const& particle, const unsigned int index)
  {
    int pdg = cfg.fInterestingPDGs[index];
    if (pdg == 0) return true; // User does not care what the PDG is
    if (particle.PdgCode() != pdg) return false;
    return true;
  }

  bool IsPrimaryCheck(Config const& cfg, simb::MCParticle const& particle, const unsigned int index)
  {
    const int isPrimaryCondition(cfg.fIsPrimary[index]);
    if (isPrimaryCondition == -1) return true;
    bool particlePrimaryStatus(particle.Mother() > 0 ? false : true);
    if (particlePrimaryStatus != isPrimaryCondition) return false;
    return true;
  }

  bool CreationProcessCheck(Config const& cfg,
                            simb::MCParticle const& particle,
                            const unsigned int index)
  {
    const std::string& process = cfg.fCreationProcesses[index];
    if (process.empty()) return true; // User does not care how the particle was created
    return particle.Process() == process;
  }

  bool EndProcessCheck(Config const& cfg,
                       simb::MCParticle const& particle,
                       const unsigned int index)
  {
    const std::string& process = cfg.fEndProcesses[index];
    if (process.empty()) return true; // User does not care how the particle ended
    return particle.EndProcess() == process;
  }

  bool MinMomentumCheck(Config const& cfg,
                        simb::MCParticle const& particle,
                        const unsigned int index)
  {
    if (cfg.fParticleMinMomentum[index] > 0 &&
        particle.Momentum(0).Vect().Mag() < cfg.fParticleMinMomentum[index])
      return false;
    return true;
  }

  bool MaxMomentumCheck(Config const& cfg,
                        simb::MCParticle const& particle,
                        const unsigned int index)
  {
    if (cfg.fParticleMaxMomentum[index] > 0 &&
        particle.Momentum(0).Vect().Mag() > cfg.fParticleMaxMomentum[index])
      return false;
    return true;
  }

  bool StartInTPCCheck(Config const& cfg,
                       simb::MCParticle const& particle,
                       const unsigned int index,
                       geo::GeometryCore const& geom)
  {
    // Firstly check if we even care if the particle starts in the TPC or not
    int demand = cfg.fStartInTPC[index];
    if (demand == 0)
      return true; // We don't care if the particle starts in the TPC or not so pass the check
    // Get TPC corresponding to starting position of particle
    geo::TPCID tpcid = geom.FindTPCAtPosition(geo::vect::toPoint(particle.Position(0).Vect()));
    // Now we need to compare if we have a TPC that we started in with whether we wanted to start in
    // a TPC at all
    if (tpcid.isValid) {
      // The particle DID start in a TPC.  Now, did we WANT this to happen
      return demand == 1;
    }
    else {
      // The particle did NOT start in a TPC.  Did we WANT this to happen?
      return demand == 2;
    }

    // Assume true by default
    return true;
  }

  bool StopInTPCCheck(Config const& cfg,
                      simb::MCParticle const& particle,
                      const unsigned int index,
                      geo::GeometryCore const& geom)
  {
    // Firstly check if we even care if the particle stops in the TPC or not
    int demand = cfg.fStopInTPC[index];
    if (demand == 0)
      return true; // We don't care if the particle stops in the TPC or not so pass the check
    // Get final position of particle
    auto const final_position = particle.Position(particle.NumberTrajectoryPoints() - 1).Vect();

    geo::TPCID tpcid = geom.FindTPCAtPosition(geo::vect::toPoint(final_position));
    // Now we need to compare if we have a TPC that we stopped in with whether we wanted to stop in
    // a TPC at all
    if (tpcid.isValid) {
      // The particle DID stop in a TPC.  Now, did we WANT this to happen
      return demand == 1;
    }
    else {
      // The particle did NOT stop in a TPC.  Did we WANT this to happen?
      return demand == 2;
    }

    // Assume true by default
    return true;
  }

  bool TPCTrajLengthCheck(Config const& cfg,
                          simb::MCParticle const& particle,
                          const unsigned int index,
                          geo::GeometryCore const& geom)
  {
    double min_traj_length = cfg.fParticleMinTPCLength[index];

    // Firstly, if we don't care about the TPC trajectory length then pass the check
    if (min_traj_length < 0) return true;

    // Now the hard bit
    // To do this, we need to collect the sequential particle positions which are contained in the
    // TPC into segments.  The reason for doing this is that the particle may enter a TPC, leave it
    // and enter it again and if this isn't taken into account, the length might be grossly
    // overestimated.
    // It is easiest to store the positions in a vector of vectors
    bool OK = false;
    std::vector<std::vector<TVector3>> position_segments;
    // We are also going to need an empty vector to store in the above vector
    std::vector<TVector3> position_segment;
    // Loop through the trajectory points
    for (unsigned int i = 0; i < particle.NumberTrajectoryPoints(); i++) {
      // Extract the current position of the particle
      geo::TPCID curr_tpcid =
        geom.FindTPCAtPosition(geo::vect::toPoint(particle.Position(i).Vect()));
      // There are a couple of things to check here.  If the particle is currently in the TPC, then
      // we need to store that particular position.  If it is NOT in the TPC, then its either exited
      // the TPC or has not yet entered.  If it has just exited, then the position_segment should
      // have some positions stored in it, it which case we now need to store this segment.  If it
      // has not yet entered the TPC, then we don't need to do anything.
      // If it is currently in the TPC
      if (curr_tpcid.isValid) position_segment.push_back(particle.Position(i).Vect());
      // It has just exited the TPC
      else if (position_segment.size() > 0) {
        // Store the segment
        position_segments.push_back(position_segment);
        // Now reset the segment
        position_segment.clear();
      }
      // There is nothing to do because the particle has remained outside of the TPC
    }
    // We need to check once more if the position_segment vector has been filled
    if (position_segment.size() > 0) {
      position_segments.push_back(position_segment);
      position_segment.clear();
    }
    // Now lets check the length of each segment
    // Firstly, if we didn't store a segment then the particle fails the check
    if (position_segments.size() == 0) return false;
    // Now loop through the segments and check if they are above threshold
    for (unsigned int i = 0; i < position_segments.size(); i++) {
      double segment_length = CalculateLength(position_segments[i]);
      if (segment_length > min_traj_length) {
        // We found a track segment in the TPC which passes the length threshold so don't flag as
        // bad
        OK = true;
        break;
      }
    }
    if (!OK) return false;

    return true;
  }

  double CalculateLength(const std::vector<TVector3>& position_segment)
  {
    double length = 0;
    // Check how many points we have in the segment.  If it is one or less, there is nothing to
    // calculate so return 0
    if (position_segment.size() <= 1) return length;

    // Now we need to compare every adjacent pair of positions to work out the length of this
    // segment
    for (unsigned int i = 1; i < position_segment.size(); i++) {
      length += (position_segment[i] - position_segment[i - 1]).Mag();
    }

    return length;
  }

  void VerifyElementRequest(Config const& cfg, const unsigned int index)
  {
    if (index > cfg.fInterestingPDGs.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index
        << " from InterestingPDGs vector which is size " << cfg.fInterestingPDGs.size() << "\n";
    if (index > cfg.fIsPrimary.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index << " from IsPrimary vector which is size "
        << cfg.fIsPrimary.size() << "\n";
    if (index > cfg.fParticleMinMomentum.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index
        << " from ParticleMinMomentum vector which is size " << cfg.fParticleMinMomentum.size()
        << "\n";
    if (index > cfg.fParticleMaxMomentum.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index
        << " from ParticleMaxMomentum vector which is size " << cfg.fParticleMaxMomentum.size()
        << "\n";
    if (index > cfg.fStartInTPC.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index << " from StartInTPC vector which is size "
        << cfg.fStartInTPC.size() << "\n";
    if (index > cfg.fStopInTPC.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index << " from StopInTPC vector which is size "
        << cfg.fStopInTPC.size() << "\n";
    if (index > cfg.fParticleMinTPCLength.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index
        << " from ParticleMinTPCLength vector which is size " << cfg.fParticleMinTPCLength.size()
        << "\n";
    if (index > cfg.fCreationProcesses.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index
        << " from CreationProcesses vector which is size " << cfg.fCreationProcesses.size() << "\n";
    if (index > cfg.fEndProcesses.size())
      throw art::Exception(art::errors::InvalidNumber) // PHLEX-TRANSITIONAL: exception type
        << "Bounds error:  Requested element " << index
        << " from EndProcesses vector which is size " << cfg.fEndProcesses.size() << "\n";
    return;
  }

} // namespace filt::larg4particlefilter
