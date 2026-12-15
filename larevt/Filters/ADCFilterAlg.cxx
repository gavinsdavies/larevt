////////////////////////////////////////////////////////////////////////
//
// ADCFilterAlg: see ADCFilterAlg.h.
// Code moved from ADCFilter_module.cc (msoderbe@syr.edu).
//
////////////////////////////////////////////////////////////////////////

#include "larevt/Filters/ADCFilterAlg.h"

#include "lardataobj/RawData/RawDigit.h"
#include "lardataobj/RawData/raw.h"
#include "larevt/CalibrationDBI/Interface/ChannelStatusProvider.h"

#include <algorithm>
#include <vector>

namespace filter {

  //-------------------------------------------------
  bool digitAboveADCThreshold(ADCFilterConfig const& cfg, raw::RawDigit const& digit)
  {
    //get ADC values after decompressing
    std::vector<short> rawadc(digit.Samples());
    raw::Uncompress(digit.ADCs(), rawadc, digit.Compression());
    short max = *std::max_element(rawadc.begin(), rawadc.end()) - digit.GetPedestal();
    return max >= cfg.minADC;
  }

  //-------------------------------------------------
  bool passesADCFilter(ADCFilterConfig const& cfg,
                       std::vector<raw::RawDigit> const& rawdigits,
                       lariov::ChannelStatusProvider const& channelFilter)
  {
    // look through the good channels
    for (const raw::RawDigit& digit : rawdigits) {
      if (!channelFilter.IsGood(digit.Channel())) continue;
      if (digitAboveADCThreshold(cfg, digit))
        return true; //found one ADC value above threshold, pass filter
    }

    return false; //didn't find ADC above threshold
  }

} // namespace filter
