/**
 * @file   ADCFilterAlg_test.cxx
 * @brief  Characterization tests of filter::digitAboveADCThreshold() and
 *         filter::passesADCFilter(), extracted from ADCFilter_module.cc
 *
 * Expected values are traced from the ORIGINAL module at v10_00_21
 * (`git show v10_00_21:larevt/Filters/ADCFilter_module.cc`), cited as "orig Lnn".
 * Relevant original lines:
 *   L52 `if (!rawdigits.size()) return false;`
 *   L58 loop over digits, in input order
 *   L59 `if (!channelFilter.IsGood(digit.Channel())) continue;`
 *   L61 `std::vector<short> rawadc(digit.Samples());`
 *   L62 `raw::Uncompress(digit.ADCs(), rawadc, digit.Compression());`
 *   L63 `short max = *std::max_element(...) - digit.GetPedestal();`
 *   L64 `if (max >= fMinADC) return true;`   (fMinADC is a double, L37)
 *   L67 `return false;`
 *
 * Not tested, by design: a digit with Samples() == 0 on a good channel
 * (orig L63 dereferences end() of an empty vector: undefined behaviour), a digit
 * with more stored ADCs than Samples() (out-of-bounds write in raw::Uncompress),
 * compressions other than raw::kNone (lardataobj code), and the module's
 * art boundary (getProduct, ServiceHandle, the L52 guard before the service).
 */

#define BOOST_TEST_MODULE (ADCFilterAlg_test)
#include "boost/test/unit_test.hpp"

// LArSoft libraries
#include "lardataobj/RawData/RawDigit.h"
#include "larcoreobj/SimpleTypesAndConstants/RawTypes.h"
#include "larevt/CalibrationDBI/Interface/ChannelStatusProvider.h"
#include "larevt/Filters/ADCFilterAlg.h"

// C/C++ standard library
#include <cstddef>
#include <set>
#include <utility>
#include <vector>

namespace {

  // Builds a kNone digit. Fields read by the algorithm: Channel(), Samples(),
  // ADCs(), Compression() and GetPedestal(). Sigma is left at its default.
  raw::RawDigit makeDigit(raw::ChannelID_t channel,
                          std::vector<short> const& adcs,
                          float pedestal = 0.f)
  {
    raw::RawDigit digit(channel, adcs.size(), adcs, raw::kNone);
    digit.SetPedestal(pedestal);
    return digit;
  }

  // Same, but with an explicit Samples() value different from adcs.size().
  raw::RawDigit makeDigitWithSamples(raw::ChannelID_t channel,
                                     std::size_t samples,
                                     std::vector<short> const& adcs,
                                     float pedestal)
  {
    raw::RawDigit digit(channel, samples, adcs, raw::kNone);
    digit.SetPedestal(pedestal);
    return digit;
  }

  // A digit whose waveform peaks at `peak` ADC counts (with a pedestal of
  // 1000), on `channel`: the pedestal-subtracted maximum is `peak - 1000`.
  raw::RawDigit makePeakDigit(raw::ChannelID_t channel, short peak)
  {
    return makeDigit(channel, {990, peak, 995}, 1000.f);
  }

  // Test-only channel status. IsGood() is the library default
  // (present && !bad && !noisy); the override only records the channels asked.
  class TestChannelStatus : public lariov::ChannelStatusProvider {
  public:
    TestChannelStatus(raw::ChannelID_t maxPresent,
                      std::set<raw::ChannelID_t> bad = {},
                      std::set<raw::ChannelID_t> noisy = {})
      : fMaxPresent{maxPresent}, fBad{std::move(bad)}, fNoisy{std::move(noisy)}
    {}

    bool IsPresent(raw::ChannelID_t channel) const override { return channel <= fMaxPresent; }
    bool IsBad(raw::ChannelID_t channel) const override { return fBad.count(channel) > 0; }
    bool IsNoisy(raw::ChannelID_t channel) const override { return fNoisy.count(channel) > 0; }
    bool IsGood(raw::ChannelID_t channel) const override
    {
      fAsked.push_back(channel);
      return lariov::ChannelStatusProvider::IsGood(channel);
    }
    ChannelSet_t GoodChannels() const override { return {}; }
    ChannelSet_t BadChannels() const override { return fBad; }
    ChannelSet_t NoisyChannels() const override { return fNoisy; }

    /// Channels passed to IsGood(), in call order.
    std::vector<raw::ChannelID_t> const& asked() const { return fAsked; }

  private:
    raw::ChannelID_t fMaxPresent;
    std::set<raw::ChannelID_t> fBad;
    std::set<raw::ChannelID_t> fNoisy;
    mutable std::vector<raw::ChannelID_t> fAsked;
  };

} // namespace

//------------------------------------------------------------------------------
// digitAboveADCThreshold(): no channel status needed
//------------------------------------------------------------------------------

BOOST_AUTO_TEST_CASE(max_equal_to_threshold_passes)
{
  // orig L63: max element 1030, pedestal 1000 -> 30.0 -> short 30.
  // orig L64: 30 >= 30.0 is true, so the comparison is ">=" and not ">".
  // Extracted L26: `return max >= cfg.minADC;` same.
  BOOST_TEST(filter::digitAboveADCThreshold({30.}, makePeakDigit(1, 1030)));
}

BOOST_AUTO_TEST_CASE(max_above_threshold_passes)
{
  // orig L63: 1031 - 1000 = 31; L64: 31 >= 30 true.
  BOOST_TEST(filter::digitAboveADCThreshold({30.}, makePeakDigit(1, 1031)));
}

BOOST_AUTO_TEST_CASE(max_below_threshold_fails)
{
  // orig L63: 1029 - 1000 = 29; L64: 29 >= 30 false.
  BOOST_TEST(!filter::digitAboveADCThreshold({30.}, makePeakDigit(1, 1029)));
}

BOOST_AUTO_TEST_CASE(fractional_pedestal_truncates_to_short_issue2)
{
  // orig L63: `short max = <short> - <float>`; the float result is converted to
  // short by truncation toward zero. Values below are exact in float.
  // 1029 - 999.5 = 29.5 -> 29: fails MinADC 30, passes MinADC 29 (L64).
  raw::RawDigit const half = makeDigit(1, {1029}, 999.5f);
  BOOST_TEST(!filter::digitAboveADCThreshold({30.}, half));
  BOOST_TEST(filter::digitAboveADCThreshold({29.}, half));
  // 1029 - 999.25 = 29.75 -> 29 (truncation, not rounding to 30).
  raw::RawDigit const threeQuarter = makeDigit(1, {1029}, 999.25f);
  BOOST_TEST(!filter::digitAboveADCThreshold({30.}, threeQuarter));
  BOOST_TEST(filter::digitAboveADCThreshold({29.}, threeQuarter));
}

BOOST_AUTO_TEST_CASE(negative_fraction_truncates_toward_zero_issue2)
{
  // orig L63: samples {0}, pedestal 1.5 -> 0 - 1.5 = -1.5 -> short -1 (toward
  // zero; a floor would give -2).
  // orig L64: -1 >= -1.0 true; -1 >= -0.5 false.
  raw::RawDigit const digit = makeDigit(1, {0}, 1.5f);
  BOOST_TEST(filter::digitAboveADCThreshold({-1.}, digit));
  BOOST_TEST(!filter::digitAboveADCThreshold({-0.5}, digit));
  // pedestal 0.5 -> 0 - 0.5 = -0.5 -> short 0: passes MinADC 0.
  BOOST_TEST(filter::digitAboveADCThreshold({0.}, makeDigit(1, {0}, 0.5f)));
}

BOOST_AUTO_TEST_CASE(threshold_is_compared_as_double)
{
  // orig L37, L44: fMinADC is a double; L64 compares short 30 with it.
  // 30 >= 29.5 true; 30 >= 30.5 false.
  raw::RawDigit const digit = makePeakDigit(1, 1030);
  BOOST_TEST(filter::digitAboveADCThreshold({29.5}, digit));
  BOOST_TEST(!filter::digitAboveADCThreshold({30.5}, digit));
}

BOOST_AUTO_TEST_CASE(only_positive_peak_counts_issue3)
{
  // orig L63: std::max_element picks 1000 from {900, 1000, 950}; pedestal 1000
  // -> 0. The -100 excursion is never looked at.
  // L64: 0 >= 30 false, but 0 >= 0 true (the maximum itself is used).
  raw::RawDigit const negativeLobe = makeDigit(1, {900, 1000, 950}, 1000.f);
  BOOST_TEST(!filter::digitAboveADCThreshold({30.}, negativeLobe));
  BOOST_TEST(filter::digitAboveADCThreshold({0.}, negativeLobe));
  // Waveform entirely below the pedestal: max 950 - 1000 = -50, so even
  // MinADC -49 fails, MinADC -50 passes.
  raw::RawDigit const allBelow = makeDigit(1, {900, 950, 920}, 1000.f);
  BOOST_TEST(!filter::digitAboveADCThreshold({-49.}, allBelow));
  BOOST_TEST(filter::digitAboveADCThreshold({-50.}, allBelow));
}

BOOST_AUTO_TEST_CASE(peak_position_does_not_matter)
{
  // orig L63: max_element scans the whole vector; peak first or last, 1050
  // - 1000 = 50 >= 30 (L64) either way.
  BOOST_TEST(filter::digitAboveADCThreshold({30.}, makeDigit(1, {1050, 990, 990}, 1000.f)));
  BOOST_TEST(filter::digitAboveADCThreshold({30.}, makeDigit(1, {990, 990, 1050}, 1000.f)));
}

BOOST_AUTO_TEST_CASE(unset_pedestal_is_zero)
{
  // RawDigit constructor leaves the pedestal at 0 (RawDigit.h doc).
  // orig L63: 50 - 0 = 50; L64: 50 >= 30 true, 50 >= 51 false.
  raw::RawDigit const digit = makeDigit(1, {10, 50, 20});
  BOOST_TEST(filter::digitAboveADCThreshold({30.}, digit));
  BOOST_TEST(!filter::digitAboveADCThreshold({51.}, digit));
}

BOOST_AUTO_TEST_CASE(samples_longer_than_adcs_pads_with_zero_quirk)
{
  // Quirk, not in the migration notes. orig L61 sizes rawadc by Samples() (4),
  // value-initialised to 0; L62 (kNone) copies only the 2 stored ADCs:
  // rawadc = {-5, -3, 0, 0}. L63: max = 0, pedestal -30 -> 30.
  // L64: 30 >= 30 true. Without the padding, max would be -3 -> 27 and fail.
  raw::RawDigit const digit = makeDigitWithSamples(1, 4, {-5, -3}, -30.f);
  BOOST_TEST(filter::digitAboveADCThreshold({30.}, digit));
  BOOST_TEST(!filter::digitAboveADCThreshold({31.}, digit));
}

//------------------------------------------------------------------------------
// passesADCFilter(): needs a ChannelStatusProvider (TestChannelStatus)
//------------------------------------------------------------------------------

BOOST_AUTO_TEST_CASE(empty_collection_is_false_and_provider_untouched)
{
  // orig L52 returns false before the provider is even fetched; the extracted
  // loop (L35-39) does not run, so no IsGood call is made either.
  TestChannelStatus const status{100};
  BOOST_TEST(!filter::passesADCFilter({0.}, std::vector<raw::RawDigit>{}, status));
  BOOST_TEST(status.asked().empty());
}

BOOST_AUTO_TEST_CASE(passing_digit_on_good_channel_passes)
{
  // orig L59 channel 5 is good; L63 1100 - 1000 = 100; L64 100 >= 30 true.
  TestChannelStatus const status{100};
  std::vector<raw::RawDigit> const digits{makePeakDigit(5, 1100)};
  BOOST_TEST(filter::passesADCFilter({30.}, digits, status));
}

BOOST_AUTO_TEST_CASE(passing_digit_on_bad_channel_is_skipped)
{
  // orig L59: channel 5 is bad, IsGood false -> `continue`; the loop ends and
  // L67 returns false although the digit would pass (100 >= 30).
  TestChannelStatus const status{100, /*bad*/ {5}};
  std::vector<raw::RawDigit> const digits{makePeakDigit(5, 1100)};
  BOOST_TEST(!filter::passesADCFilter({30.}, digits, status));
  BOOST_TEST((status.asked() == std::vector<raw::ChannelID_t>{5}));
}

BOOST_AUTO_TEST_CASE(noisy_and_absent_channels_are_skipped)
{
  // orig L59 with the provider's default IsGood (present && !bad && !noisy):
  // channel 2 noisy, channel 3 bad, channel 200 not present (maxPresent 100).
  // All three are skipped, all three would pass L64; L67 returns false.
  TestChannelStatus const status{100, /*bad*/ {3}, /*noisy*/ {2}};
  std::vector<raw::RawDigit> const digits{
    makePeakDigit(2, 1100), makePeakDigit(3, 1100), makePeakDigit(200, 1100)};
  BOOST_TEST(!filter::passesADCFilter({30.}, digits, status));
  BOOST_TEST((status.asked() == std::vector<raw::ChannelID_t>{2, 3, 200}));
}

BOOST_AUTO_TEST_CASE(bad_digit_skipped_then_later_good_digit_passes)
{
  // orig L58-59: first digit (channel 3, bad) skipped by `continue`; second
  // digit (channel 4, good) reaches L64 with 100 >= 30 and returns true (L64).
  TestChannelStatus const status{100, /*bad*/ {3}};
  std::vector<raw::RawDigit> const digits{makePeakDigit(3, 1100), makePeakDigit(4, 1100)};
  BOOST_TEST(filter::passesADCFilter({30.}, digits, status));
  BOOST_TEST((status.asked() == std::vector<raw::ChannelID_t>{3, 4}));
}

BOOST_AUTO_TEST_CASE(search_stops_at_first_passing_digit)
{
  // orig L58-64: channel 1 fails (1010 - 1000 = 10 < 30), channel 2 passes
  // (L64 returns true), channel 3 is never reached. IsGood is called in input
  // order for channels 1 and 2 only.
  TestChannelStatus const status{100};
  std::vector<raw::RawDigit> const digits{
    makePeakDigit(1, 1010), makePeakDigit(2, 1100), makePeakDigit(3, 1100)};
  BOOST_TEST(filter::passesADCFilter({30.}, digits, status));
  BOOST_TEST((status.asked() == std::vector<raw::ChannelID_t>{1, 2}));
}

BOOST_AUTO_TEST_CASE(no_digit_passes_visits_all_in_order)
{
  // orig L58-64: no digit reaches 30 (10, 20, 29); the loop runs to the end
  // and L67 returns false. IsGood is called for 1, 2, 3 in input order.
  TestChannelStatus const status{100};
  std::vector<raw::RawDigit> const digits{
    makePeakDigit(1, 1010), makePeakDigit(2, 1020), makePeakDigit(3, 1029)};
  BOOST_TEST(!filter::passesADCFilter({30.}, digits, status));
  BOOST_TEST((status.asked() == std::vector<raw::ChannelID_t>{1, 2, 3}));
}

BOOST_AUTO_TEST_CASE(threshold_decides_collection_result)
{
  // Same collection, two thresholds. Best digit: 1030 - 1000 = 30 (orig L63).
  // L64: 30 >= 30 true -> true; 30 >= 31 false for every digit -> false (L67).
  TestChannelStatus const status{100};
  std::vector<raw::RawDigit> const digits{makePeakDigit(1, 1010), makePeakDigit(2, 1030)};
  BOOST_TEST(filter::passesADCFilter({30.}, digits, status));
  BOOST_TEST(!filter::passesADCFilter({31.}, digits, status));
}
