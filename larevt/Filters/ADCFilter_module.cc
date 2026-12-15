////////////////////////////////////////////////////////////////////////
//
// ADCFilter class:
// Algorithm to ignore events with no ADC values
// above user-defined threshold.
//
// msoderbe@syr.edu
//
// The decision itself is in ADCFilterAlg (framework-free); this module
// reads the configuration and the RawDigits, looks up the channel status
// provider and returns the decision.
//
////////////////////////////////////////////////////////////////////////

#include <string>
#include <vector>

//Framework Includes
#include "art/Framework/Core/EDFilter.h"
#include "art/Framework/Core/ModuleMacros.h"
#include "art/Framework/Principal/Event.h"
#include "art/Framework/Services/Registry/ServiceHandle.h"
#include "fhiclcpp/ParameterSet.h"

//Larsoft Includes
#include "lardataobj/RawData/RawDigit.h"
#include "larevt/CalibrationDBI/Interface/ChannelStatusProvider.h"
#include "larevt/CalibrationDBI/Interface/ChannelStatusService.h"
#include "larevt/Filters/ADCFilterAlg.h"

namespace filter {

  class ADCFilter : public art::EDFilter {

  public:
    explicit ADCFilter(fhicl::ParameterSet const&);

  private:
    bool filter(art::Event& evt);

    // Declaration order fixes the FHiCL lookup order: DigitModuleLabel, then MinADC.
    std::string const fDigitModuleLabel;
    ADCFilterConfig const fConfig;
  }; // class ADCFilter

  //-------------------------------------------------
  ADCFilter::ADCFilter(fhicl::ParameterSet const& pset)
    : EDFilter{pset}
    , fDigitModuleLabel{pset.get<std::string>("DigitModuleLabel")}
    , fConfig{pset.get<double>("MinADC")}
  {}

  //-------------------------------------------------
  bool ADCFilter::filter(art::Event& evt)
  {
    //Read in raw data
    auto const& rawdigits = evt.getProduct<std::vector<raw::RawDigit>>(fDigitModuleLabel);
    // Kept here, before the service lookup, as in the original: an event with no
    // RawDigits fails without touching ChannelStatusService.
    if (!rawdigits.size()) return false;

    lariov::ChannelStatusProvider const& channelFilter =
      art::ServiceHandle<lariov::ChannelStatusService const>()->GetProvider();

    return passesADCFilter(fConfig, rawdigits, channelFilter);
  }

  DEFINE_ART_MODULE(ADCFilter)

} //namespace filter
