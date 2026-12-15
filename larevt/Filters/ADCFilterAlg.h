////////////////////////////////////////////////////////////////////////
//
// ADCFilterAlg:
// Framework-free decision of the ADCFilter module: does any good
// channel have a pedestal-subtracted ADC value at or above a threshold?
//
// Extracted from ADCFilter_module.cc (msoderbe@syr.edu).
//
////////////////////////////////////////////////////////////////////////
#ifndef LAREVT_FILTERS_ADCFILTERALG_H
#define LAREVT_FILTERS_ADCFILTERALG_H

#include "lardataobj/RawData/RawDigit.h"
#include "larevt/CalibrationDBI/Interface/ChannelStatusProvider.h"

#include <vector>

namespace filter {

  /// Configuration of the ADC filter decision. Defaults live in the FHiCL lookup of
  /// the module, not here.
  struct ADCFilterConfig {
    double minADC; ///< FHiCL "MinADC"
  };

  /// Whether the uncompressed waveform of `digit`, minus its pedestal, reaches
  /// `cfg.minADC` at its maximum sample. Does not look at channel status.
  bool digitAboveADCThreshold(ADCFilterConfig const& cfg, raw::RawDigit const& digit);

  /// Filter decision: true if any digit on a good channel (per `channelFilter`)
  /// passes digitAboveADCThreshold(); digits are checked in input order and the
  /// search stops at the first one that passes. False for an empty collection.
  bool passesADCFilter(ADCFilterConfig const& cfg,
                       std::vector<raw::RawDigit> const& rawdigits,
                       lariov::ChannelStatusProvider const& channelFilter);

} // namespace filter

#endif // LAREVT_FILTERS_ADCFILTERALG_H
