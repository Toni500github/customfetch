#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "core_modules.hh"
#include "fmt/format.h"
#include "fmt/ranges.h"
#include "libcufetch/common.hh"
#include "platform.hpp"
#include "switch_fnv1a.hpp"
#include "util/android.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

#if CF_ANDROID
// https://en.wikipedia.org/wiki/List_of_Qualcomm_Snapdragon_systems_on_chips
// by Toni500git
static std::string detect_qualcomm(const std::string& model_name)
{
    switch (fnv1a32::hash(str_toupper(model_name)))
    {
        case "SM8750-AB"_fnv1a32: return "Snapdragon 8 Elite";
        case "SM8635"_fnv1a32:    return "Snapdragon 8s Gen 3";
        case "SM8650-AC"_fnv1a32: return "Snapdragon 8 Gen 3 for Galaxy";
        case "SM8650"_fnv1a32:    return "Snapdragon 8 Gen 3";
        case "SM8550-AC"_fnv1a32: return "Snapdragon 8 Gen 2 for Galaxy";
        case "SM8550"_fnv1a32:    return "Snapdragon 8 Gen 2";
        case "SM8475"_fnv1a32:    return "Snapdragon 8+ Gen 1";
        case "SM8450"_fnv1a32:    return "Snapdragon 8 Gen 1";

        case "SM7450-AB"_fnv1a32: return "Snapdragon 7 Gen 1";
        case "SM7475-AB"_fnv1a32: return "Snapdragon 7+ Gen 2";
        case "SM7435-AB"_fnv1a32: return "Snapdragon 7s Gen 2";
        case "SM7550-AB"_fnv1a32: return "Snapdragon 7 Gen 3";
        case "SM7675-AB"_fnv1a32: return "Snapdragon 7+ Gen 3";
        case "SM7635"_fnv1a32:    return "Snapdragon 7s Gen 3";

        case "SM6375-AC"_fnv1a32: return "Snapdragon 6s Gen 3";
        case "SM6475-AB"_fnv1a32: return "Snapdragon 6 Gen 3";
        case "SM6115-AC"_fnv1a32: return "Snapdragon 6s Gen 1";
        case "SM6450"_fnv1a32:    return "Snapdragon 6 Gen 1";

        case "SM4635"_fnv1a32: return "Snapdragon 4s Gen 2";
        case "SM4450"_fnv1a32: return "Snapdragon 4 Gen 2";
        case "SM4375"_fnv1a32: return "Snapdragon 4 Gen 1";

        // adding fastfetch's many missing chips names
        case "MSM8225Q"_fnv1a32:
        case "MSM8625Q"_fnv1a32:
        case "MSM8210"_fnv1a32:
        case "MSM8610"_fnv1a32:
        case "MSM8212"_fnv1a32:
        case "MSM8612"_fnv1a32:  return "Snapdragon 200";

        case "MSM8905"_fnv1a32:   return "205";  // Qualcomm 205
        case "MSM8208"_fnv1a32:   return "Snapdragon 208";
        case "MSM8909"_fnv1a32:   return "Snapdragon 210";
        case "MSM8909AA"_fnv1a32: return "Snapdragon 212";
        case "QM215"_fnv1a32:     return "215";

        // holy crap
        case "APQ8026"_fnv1a32:
        case "MSM8226"_fnv1a32:
        case "MSM8926"_fnv1a32:
        case "APQ8028"_fnv1a32:
        case "MSM8228"_fnv1a32:
        case "MSM8628"_fnv1a32:
        case "MSM8928"_fnv1a32:
        case "MSM8230"_fnv1a32:
        case "MSM8630"_fnv1a32:
        case "MSM8930"_fnv1a32:
        case "MSM8930AA"_fnv1a32:
        case "APQ8030AB"_fnv1a32:
        case "MSM8230AB"_fnv1a32:
        case "MSM8630AB"_fnv1a32:
        case "MSM8930AB"_fnv1a32: return "Snapdragon 400";

        case "APQ8016"_fnv1a32:
        case "MSM8916"_fnv1a32:   return "Snapdragon 410";
        case "MSM8929"_fnv1a32:   return "Snapdragon 415";
        case "MSM8917"_fnv1a32:   return "Snapdragon 425";
        case "MSM8920"_fnv1a32:   return "Snapdragon 427";
        case "MSM8937"_fnv1a32:   return "Snapdragon 430";
        case "MSM8940"_fnv1a32:   return "Snapdragon 435";
        case "SDM429"_fnv1a32:    return "Snapdragon 429";
        case "SDM439"_fnv1a32:    return "Snapdragon 439";
        case "SDM450"_fnv1a32:    return "Snapdragon 450";
        case "SM4250-AA"_fnv1a32: return "Snapdragon 460";
        case "SM4350"_fnv1a32:    return "Snapdragon 480";
        case "SM4350-AC"_fnv1a32: return "Snapdragon 480+";

        case "APQ8064-1AA"_fnv1a32:
        case "APQ8064M"_fnv1a32:
        case "APQ8064T"_fnv1a32:
        case "APQ8064AB"_fnv1a32:   return "Snapdragon 600";

        case "MSM8936"_fnv1a32:   return "Snapdragon 610";
        case "MSM8939"_fnv1a32:   return "Snapdragon 615";
        case "MSM8952"_fnv1a32:   return "Snapdragon 617";
        case "MSM8953"_fnv1a32:   return "Snapdragon 625";
        case "SDM630"_fnv1a32:    return "Snapdragon 630";
        case "SDM632"_fnv1a32:    return "Snapdragon 632";
        case "SDM636"_fnv1a32:    return "Snapdragon 636";
        case "MSM8956"_fnv1a32:   return "Snapdragon 650";
        case "MSM8976"_fnv1a32:   return "Snapdragon 652";
        case "SDA660"_fnv1a32:
        case "SDM660"_fnv1a32:    return "Snapdragon 660";
        case "SM6115"_fnv1a32:    return "Snapdragon 662";
        case "SM6125"_fnv1a32:    return "Snapdragon 665";
        case "SDM670"_fnv1a32:    return "Snapdragon 670";
        case "SM6150"_fnv1a32:    return "Snapdragon 675";
        case "SM6150-AC"_fnv1a32: return "Snapdragon 678";
        case "SM6225"_fnv1a32:    return "Snapdragon 680";
        case "SM6225-AD"_fnv1a32: return "Snapdragon 685";
        case "SM6350"_fnv1a32:    return "Snapdragon 690";
        case "SM6375"_fnv1a32:    return "Snapdragon 695";

        case "SDM710"_fnv1a32:    return "Snapdragon 710";
        case "SDM712"_fnv1a32:    return "Snapdragon 712";
        case "SM7125"_fnv1a32:    return "Snapdragon 720G";
        case "SM7150-AA"_fnv1a32: return "Snapdragon 730";
        case "SM7150-AB"_fnv1a32: return "Snapdragon 730G";
        case "SM7150-AC"_fnv1a32: return "Snapdragon 732G";
        case "SM7225"_fnv1a32:    return "Snapdragon 750G";
        case "SM7250-AA"_fnv1a32: return "Snapdragon 765";
        case "SM7250-AB"_fnv1a32: return "Snapdragon 765G";
        case "SM7250-AC"_fnv1a32: return "Snapdragon 768G";
        case "SM7325"_fnv1a32:    return "Snapdragon 778G";
        case "SM7325-AE"_fnv1a32: return "Snapdragon 778G+";
        case "SM7350-AB"_fnv1a32: return "Snapdragon 780G";
        case "SM7325-AF"_fnv1a32: return "Snapdragon 782G";

        case "APQ8074AA"_fnv1a32:
        case "MSM8274AA"_fnv1a32:
        case "MSM8674AA"_fnv1a32:
        case "MSM8974AA"_fnv1a32:
        case "MSM8274AB"_fnv1a32: return "Snapdragon 800";

        case "APQ8084"_fnv1a32:   return "Snapdragon 805";
        case "MSM8992"_fnv1a32:   return "Snapdragon 808";
        case "MSM8994"_fnv1a32:   return "Snapdragon 810";
        case "MSM8996"_fnv1a32:   return "Snapdragon 820";
        case "MSM8998"_fnv1a32:   return "Snapdragon 835";
        case "SDM845"_fnv1a32:    return "Snapdragon 845";
        case "SM8150"_fnv1a32:    return "Snapdragon 855";
        case "SM8150P"_fnv1a32:
        case "SM8150-AC"_fnv1a32: return "Snapdragon 855+";  // both 855+ and 860
        case "SM8250"_fnv1a32:    return "Snapdragon 865";
        case "SM8250-AB"_fnv1a32: return "Snapdragon 865+";
        case "SM8250-AC"_fnv1a32: return "Snapdragon 870";
        case "SM8350"_fnv1a32:    return "Snapdragon 888";
        case "SM8350-AC"_fnv1a32: return "Snapdragon 888+";
    }

    return model_name;
}

// https://en.wikipedia.org/wiki/Exynos#Current_Exynos_SoCs_(2020%E2%80%93present)
// by BurntRanch
static std::string detect_exynos(const std::string& model_name)
{
    switch (fnv1a32::hash(str_toupper(model_name)))
    {
        case "S5E3830"_fnv1a32: return "Exynos 850";
        case "S5E8805"_fnv1a32: return "Exynos 880";

        case "S5E9630"_fnv1a32: return "Exynos 980";
        case "S5E9830"_fnv1a32: return "Exynos 990";

        case "S5E9815"_fnv1a32: return "Exynos 1080";
        case "S5E8825"_fnv1a32: return "Exynos 1280";
        case "S5E8535"_fnv1a32: return "Exynos 1330";
        case "S5E8835"_fnv1a32: return "Exynos 1380";
        case "S5E8845"_fnv1a32: return "Exynos 1480";
        case "S5E8855"_fnv1a32:
            return "Exynos 1580";
            /* TODO: alot of SoCs with no ID mentioned on Wikipedia.. */

        case "S5E9840"_fnv1a32: return "Exynos 2100";
        case "S5E9925"_fnv1a32: return "Exynos 2200";
        case "S5E9945"_fnv1a32: return "Exynos 2400[e]";

        case "S5PC110"_fnv1a32: return "Exynos 3 Single 3110";
        case "S5E3470"_fnv1a32: return "Exynos 3 Quad 3470";
        /* TODO: ASSUMPTION!! I could not find the full part number for this, I'm making an assumption here. */
        case "S5E3475"_fnv1a32: return "Exynos 3 Quad 3475";

        case "S5E4210"_fnv1a32:
        case "S5PC210"_fnv1a32: return "Exynos 4 Dual 4210";

        case "S5E4212"_fnv1a32: return "Exynos 4 Dual 4212";

        case "S55E4210"_fnv1a32:
        case "S5PC220"_fnv1a32:
            return "Exynos 4 Quad 4412";

            /* TODO: Exynos 4 Quad 4415 */

        case "S5E5250"_fnv1a32:
        case "S5PC520"_fnv1a32: return "Exynos 5 Dual 5250";

        case "S5E5260"_fnv1a32: return "Exynos 5 Hexa 5260";
        case "S5E5410"_fnv1a32: return "Exynos 5 Octa 5410";
        case "S5E5420"_fnv1a32: return "Exynos 5 Octa 5420";

        /* 5800 for chromebooks */
        case "S5E5422"_fnv1a32: return "Exynos 5 Octa 5422/5800";

        case "S5E5430"_fnv1a32: return "Exynos 5 Octa 5430";
        case "S5E5433"_fnv1a32: return "Exynos 7 Octa 5433";
        case "SC57270"_fnv1a32: return "Exynos 7 Dual 7270";
        case "S5E7420"_fnv1a32: return "Exynos 7 Octa 7420";
        case "S5E7570"_fnv1a32:
            return "Exynos 7 Quad 7570";
            /* TODO: Exynos 7 Quad/Octa 7578/7580 */

        case "S5E7870"_fnv1a32: return "Exynos 7 Octa 7870";
        case "S5E7872"_fnv1a32: return "Exynos 5 7872";
        case "S5E7880"_fnv1a32: return "Exynos 7880";
        case "S5E7884"_fnv1a32: return "Exynos 7884/7885";
        case "S5E7904"_fnv1a32: return "Exynos 7904";
        case "S5E8890"_fnv1a32: return "Exynos 8 Octa 8890";
        case "S5E8895"_fnv1a32: return "Exynos 8895";
        case "S5E9609"_fnv1a32: return "Exynos 9609";
        case "S5E9610"_fnv1a32: return "Exynos 9610";
        case "S5E9611"_fnv1a32: return "Exynos 9611";
        case "S5E9810"_fnv1a32: return "Exynos 9810";
        case "S5E9820"_fnv1a32: return "Exynos 9820";
        case "S5E9825"_fnv1a32:
            return "Exynos 9825";
            /* TODO: Exynos 3 Dual 3250 */

        case "SC59110XSC"_fnv1a32: return "Exynos 9110";
        case "SC55515XBD"_fnv1a32: return "Exynos W920";
        case "SC55515XBE"_fnv1a32: return "Exynos W930";
        case "SC55535AHA"_fnv1a32: return "Exynos W1000";
    }

    return model_name;
}

// https://en.wikipedia.org/wiki/List_of_MediaTek_systems_on_chips
// by Toni500git
// i need some coffee.....
// wayland crashed and had to restart from Dimensity 1000 series.........
static std::string detect_mediatek(const std::string& model_name)
{
    switch (fnv1a32::hash(model_name))
    {
        // Helio series
        // Helio X series
        case "MT6795"_fnv1a32:
        case "MT6795M"_fnv1a32:
        case "MT6795T"_fnv1a32: return "Helio X10";

        case "MT6797"_fnv1a32:  return "Helio X20";
        case "MT6797D"_fnv1a32: return "Helio X23";
        case "MT6797X"_fnv1a32: return "Helio X27";
        case "MT6799"_fnv1a32:  return "Helio X30";

        // Helio A series
        case "MT6761V/WE"_fnv1a32:  return "Helio A20";
        case "MT6761V/WBB"_fnv1a32:
        case "MT6761V/WAB"_fnv1a32: return "Helio A22";
        case "MT6762V/WD"_fnv1a32:
        case "MT6762V/WB"_fnv1a32:  return "Helio A25";

        // Helio P series
        case "MT6755"_fnv1a32:
        case "MT6755M"_fnv1a32:    return "Helio P10";
        case "MT6755T"_fnv1a32:    return "Helio P15";
        case "MT6755S"_fnv1a32:    return "Helio P18";
        case "MT6757"_fnv1a32:     return "Helio P20";
        case "MT6762"_fnv1a32:     return "Helio P22";
        case "MT6763"_fnv1a32:     return "Helio P23";
        case "MT6763T"_fnv1a32:    return "Helio P23T";
        case "MT6757CD"_fnv1a32:   return "Helio P25";
        case "MT6757T"_fnv1a32:    return "Helio P25T";
        case "MT6758"_fnv1a32:     return "Helio P30";
        case "MT6765"_fnv1a32:     return "Helio P35";
        case "MT6771"_fnv1a32:     return "Helio P60";
        case "MT6768"_fnv1a32:     return "Helio P65";
        case "MT6771V/CT"_fnv1a32: return "Helio P70";
        case "MT6779V/CU"_fnv1a32: return "Helio P90";
        case "MT6779V/CV"_fnv1a32: return "Helio P95";

        // Helio G series
        case "MT6762G"_fnv1a32:     return "Helio G25";
        case "MT6765G"_fnv1a32:     return "Helio G35";
        case "MT6765V/XAA"_fnv1a32: return "Helio G36";
        case "MT6765V/XBA"_fnv1a32: return "Helio G36";
        case "MT6765H"_fnv1a32:     return "Helio G37";
        case "MT6765V"_fnv1a32:     return "Helio G50";
        case "MT6769V/CB"_fnv1a32:  return "Helio G70";

        case "MT6769T"_fnv1a32:
        case "MT6769V/CT"_fnv1a32:
        case "MT6769V/CU"_fnv1a32: return "Helio G80";

        case "MT6769J"_fnv1a32:    return "Helio G81";
        case "MT6769Z"_fnv1a32:    return "Helio G85";
        case "MT6769V/CZ"_fnv1a32: return "Helio G85";
        case "MT6769H"_fnv1a32:    return "Helio G88";
        case "MT6785V/CC"_fnv1a32: return "Helio G90T";
        case "MT6769G"_fnv1a32:    return "Helio G91";
        case "MT6769I"_fnv1a32:    return "Helio G92";
        case "MT6785V/CD"_fnv1a32: return "Helio G95";
        case "MT6781"_fnv1a32:     return "Helio G96";
        case "MT6781V/CD"_fnv1a32: return "Helio G96";
        case "MT6789H"_fnv1a32:    return "Helio G100";

        case "MT6789"_fnv1a32:
        case "MT6789G"_fnv1a32:
        case "MT6789U"_fnv1a32:
        case "MT6789V/CD"_fnv1a32:
        case "MT8781"_fnv1a32:
        case "MT8781V/CA"_fnv1a32:
        case "MT8781V/NB"_fnv1a32: return "Helio G99";

        // Dimensity Series
        // Dimensity 700 Series
        case "MT6833"_fnv1a32:
        case "MT6833G"_fnv1a32:
        case "MT6833V/ZA"_fnv1a32:
        case "MT6833V/NZA"_fnv1a32: return "Dimensity 700";

        case "MT6853V/ZA"_fnv1a32:
        case "MT6853V/NZA"_fnv1a32: return "Dimensity 720";

        // Dimensity 800 Series
        case "MT6873"_fnv1a32:       return "Dimensity 800";
        case "MT6853T"_fnv1a32:      return "Dimensity 800U";
        case "MT6853V/TNZA"_fnv1a32: return "Dimensity 800U";
        case "MT6875"_fnv1a32:       return "Dimensity 820";

        case "MT6833P"_fnv1a32:
        case "MT6833GP"_fnv1a32:
        case "MT6833V/PNZA"_fnv1a32: return "Dimensity 810";

        // Dimensity 900 Series
        case "MT6877V/ZA"_fnv1a32:  return "Dimensity 900";
        case "MT6855"_fnv1a32:
        case "MT6855V/AZA"_fnv1a32: return "Dimensity 930";

        // case "MT6877"_fnv1a32:
        case "MT6877T"_fnv1a32:
        case "MT6877V/TZA"_fnv1a32: return "Dimensity 920";

        // Dimensity 1000 Series
        case "MT6883Z/CZA"_fnv1a32: return "Dimensity 1000C";
        case "MT6885Z/CZA"_fnv1a32: return "Dimensity 1000L";
        case "MT6889"_fnv1a32:      return "Dimensity 1000";
        case "MT6889Z/CZA"_fnv1a32: return "Dimensity 1000+";

        case "MT6879"_fnv1a32:
        case "MT6879V/ZA"_fnv1a32:
        case "MT6879V_T/ZA"_fnv1a32: return "Dimensity 1050";

        case "MT6877"_fnv1a32:         return "Dimensity 1080 / Dimensity 920";
        case "MT6877V/TTZA"_fnv1a32:
        case "MT6877V_T/TTZA"_fnv1a32: return "Dimensity 1080";

        case "MT6891"_fnv1a32:
        case "MT6891Z/CZA"_fnv1a32:
        case "MT6891Z_Z/CZA"_fnv1a32:
        case "MT6891Z_T/CZA"_fnv1a32: return "Dimensity 1100";

        case "MT6893"_fnv1a32:
        case "MT6893Z/CZA"_fnv1a32:
        case "MT6893Z_A/CZA"_fnv1a32: return "Dimensity 1200";

        case "MT6893Z_Z/CZA"_fnv1a32:
        case "MT6893Z_T/CZA"_fnv1a32: return "Dimensity 1300";

        // Dimensity 6000 Series
        // note: Dimensity 6020 == Dimensity 700
        //       Dimensity 6080 == Dimensity 810
        case "MT6835"_fnv1a32:
        case "MT6835V/ZA"_fnv1a32:
        case "MT8755V/TZB"_fnv1a32: return "Dimensity 6100+";
        case "MT6835T"_fnv1a32:     return "Dimensity 6300";

        // Dimensity 7000 Series
        // note: Dimensity 7020 == Dimensity 930
        //       Dimensity 7030 == Dimensity 1050
        //       Dimensity 7050 == Dimensity 1080
        //       Dimensity 7300 == Dimensity 7300X
        case "MT6855V/ATZA"_fnv1a32: return "Dimensity 7025";
        case "MT6886V/TCZA"_fnv1a32: return "Dimensity 7350";

        case "MT6886"_fnv1a32:
        case "MT6886V_A/CZA"_fnv1a32:
        case "MT6886V_B/CZA"_fnv1a32: return "Dimensity 7200";

        case "MT6878"_fnv1a32:
        case "MT6878V/ZA"_fnv1a32:
        case "MT6878V_A/ZA"_fnv1a32: return "Dimensity 7300";

        // Dimensity 8000 Series
        // note: Dimensity 8020 == Dimensity 1100
        //       Dimensity 8050 == Dimensity 1300
        case "MT6895"_fnv1a32:      return "Dimensity 8000 / Dimensity 8100";
        case "MT6895Z/CZA"_fnv1a32: return "Dimensity 8000";

        // case "MT6895"_fnv1a32:
        case "MT6895Z/TCZA"_fnv1a32:
        case "MT6895Z_A/TCZA"_fnv1a32:
        case "MT6895Z_B/TCZA"_fnv1a32:
        case "MT6895ZB"_fnv1a32:
        case "MT8795"_fnv1a32:
        case "MT8795Z/TNZA"_fnv1a32:   return "Dimensity 8100";

        // case "MT6896"_fnv1a32:
        case "MT6896Z/CZA"_fnv1a32:
        case "MT6896Z_B/CZA"_fnv1a32: return "Dimensity 8200";

        case "MT6896"_fnv1a32:        return "Dimensity 8200 / Dimensity 8250";
        case "MT6896Z_C/CZA"_fnv1a32: return "Dimensity 8250";

        // case "MT6897"_fnv1a32:
        case "MT8792Z/NB"_fnv1a32: return "Dimensity 8300";

        case "MT6897"_fnv1a32:       return "Dimensity 8300 / Dimensity 8350";
        case "MT6897Z_A/ZA"_fnv1a32: return "Dimensity 8350";

        case "MT6899"_fnv1a32:
        case "MT6899Z_A/ZA"_fnv1a32: return "Dimensity 8400";

        // Dimensity 9000 Series
        case "MT6983"_fnv1a32:
        case "MT6983Z/CZA"_fnv1a32:
        case "MT8798"_fnv1a32:
        case "MT8798Z/CNZA"_fnv1a32: return "Dimensity 9000";

        // case "MT6983"_fnv1a32:
        // case "MT8798"_fnv1a32:
        case "MT6983W/CZA"_fnv1a32:
        case "MT8798Z/TNZA"_fnv1a32: return "Dimensity 9000+";

        case "MT6985"_fnv1a32:
        case "MT6985W/CZA"_fnv1a32: return "Dimensity 9200";

        // case "MT6985"_fnv1a32:
        case "MT6985W/TCZA"_fnv1a32: return "Dimensity 9200+";

        case "MT6989"_fnv1a32:
        case "MT6989W/CZA"_fnv1a32:
        case "MT8796"_fnv1a32:
        case "MT8796W/CNZA"_fnv1a32: return "Dimensity 9300";

        // case "MT6989"_fnv1a32:
        case "MT6989W/TCZA"_fnv1a32: return "Dimensity 9300+";

        case "MT6991"_fnv1a32:
        case "MT6991Z/CZA"_fnv1a32:
        case "MT6991W/CZA"_fnv1a32: return "Dimensity 9400";
    }

    return model_name;
}
#endif  // CF_ANDROID

#if CF_LINUX
struct arm_core_t
{
    std::uint32_t    implementer;
    std::uint32_t    part;
    std::string_view name;
};

struct code_name_t
{
    std::string_view code;
    std::string_view name;
};

struct soc_t
{
    std::string vendor;
    std::string name;
};

// NOLINTBEGIN(modernize-use-designated-initializers)
// The "CPU implementer" and "CPU part" of the cores that run Linux
// https://github.com/fastfetch-cli/fastfetch/blob/592e946/src/detection/cpu/cpu_arm.h
static constexpr auto arm_cores = std::to_array<arm_core_t>({
    { 0x41, 0xb36, "ARM1136" },
    { 0x41, 0xb56, "ARM1156" },
    { 0x41, 0xb76, "ARM1176" },
    { 0x41, 0xc05, "Cortex-A5" },
    { 0x41, 0xc07, "Cortex-A7" },
    { 0x41, 0xc08, "Cortex-A8" },
    { 0x41, 0xc09, "Cortex-A9" },
    { 0x41, 0xc0d, "Cortex-A17" },
    { 0x41, 0xc0e, "Cortex-A17" },
    { 0x41, 0xc0f, "Cortex-A15" },
    { 0x41, 0xd01, "Cortex-A32" },
    { 0x41, 0xd02, "Cortex-A34" },
    { 0x41, 0xd03, "Cortex-A53" },
    { 0x41, 0xd04, "Cortex-A35" },
    { 0x41, 0xd05, "Cortex-A55" },
    { 0x41, 0xd06, "Cortex-A65" },
    { 0x41, 0xd07, "Cortex-A57" },
    { 0x41, 0xd08, "Cortex-A72" },
    { 0x41, 0xd09, "Cortex-A73" },
    { 0x41, 0xd0a, "Cortex-A75" },
    { 0x41, 0xd0b, "Cortex-A76" },
    { 0x41, 0xd0c, "Neoverse-N1" },
    { 0x41, 0xd0d, "Cortex-A77" },
    { 0x41, 0xd0e, "Cortex-A76AE" },
    { 0x41, 0xd40, "Neoverse-V1" },
    { 0x41, 0xd41, "Cortex-A78" },
    { 0x41, 0xd42, "Cortex-A78AE" },
    { 0x41, 0xd43, "Cortex-A65AE" },
    { 0x41, 0xd44, "Cortex-X1" },
    { 0x41, 0xd46, "Cortex-A510" },
    { 0x41, 0xd47, "Cortex-A710" },
    { 0x41, 0xd48, "Cortex-X2" },
    { 0x41, 0xd49, "Neoverse-N2" },
    { 0x41, 0xd4a, "Neoverse-E1" },
    { 0x41, 0xd4b, "Cortex-A78C" },
    { 0x41, 0xd4c, "Cortex-X1C" },
    { 0x41, 0xd4d, "Cortex-A715" },
    { 0x41, 0xd4e, "Cortex-X3" },
    { 0x41, 0xd4f, "Neoverse-V2" },
    { 0x41, 0xd80, "Cortex-A520" },
    { 0x41, 0xd81, "Cortex-A720" },
    { 0x41, 0xd82, "Cortex-X4" },
    { 0x41, 0xd83, "Neoverse-V3AE" },
    { 0x41, 0xd84, "Neoverse-V3" },
    { 0x41, 0xd85, "Cortex-X925" },
    { 0x41, 0xd87, "Cortex-A725" },
    { 0x41, 0xd88, "Cortex-A520AE" },
    { 0x41, 0xd89, "Cortex-A720AE" },
    { 0x41, 0xd8a, "C1-Nano" },
    { 0x41, 0xd8b, "C1-Pro" },
    { 0x41, 0xd8c, "C1-Ultra" },
    { 0x41, 0xd8e, "Neoverse-N3" },
    { 0x41, 0xd8f, "Cortex-A320" },
    { 0x41, 0xd90, "C1-Premium" },

    { 0x42, 0x00f, "Brahma-B15" },
    { 0x42, 0x100, "Brahma-B53" },
    { 0x42, 0x516, "ThunderX2" },

    { 0x43, 0x0a0, "ThunderX" },
    { 0x43, 0x0a1, "ThunderX-88XX" },
    { 0x43, 0x0a2, "ThunderX-81XX" },
    { 0x43, 0x0a3, "ThunderX-83XX" },
    { 0x43, 0x0af, "ThunderX2-99xx" },
    { 0x43, 0x0b0, "OcteonTX2" },
    { 0x43, 0x0b1, "OcteonTX2-98XX" },
    { 0x43, 0x0b2, "OcteonTX2-96XX" },
    { 0x43, 0x0b3, "OcteonTX2-95XX" },
    { 0x43, 0x0b4, "OcteonTX2-95XXN" },
    { 0x43, 0x0b5, "OcteonTX2-95XXMM" },
    { 0x43, 0x0b6, "OcteonTX2-95XXO" },
    { 0x43, 0x0b8, "ThunderX3-T110" },

    { 0x46, 0x001, "A64FX" },
    { 0x46, 0x003, "MONAKA" },

    { 0x48, 0xd01, "TaiShan-v110" },
    { 0x48, 0xd02, "TaiShan-v120" },
    { 0x48, 0xd40, "Cortex-A76" },
    { 0x48, 0xd41, "Cortex-A77" },

    { 0x4e, 0x000, "Denver" },
    { 0x4e, 0x003, "Denver-2" },
    { 0x4e, 0x004, "Carmel" },
    { 0x4e, 0x010, "Olympus" },

    { 0x50, 0x000, "X-Gene" },

    { 0x51, 0x001, "Oryon 1" },
    { 0x51, 0x002, "Oryon 2" },
    { 0x51, 0x00f, "Scorpion" },
    { 0x51, 0x02d, "Scorpion" },
    { 0x51, 0x04d, "Krait" },
    { 0x51, 0x06f, "Krait" },
    { 0x51, 0x201, "Kryo" },
    { 0x51, 0x205, "Kryo" },
    { 0x51, 0x211, "Kryo" },
    { 0x51, 0x800, "Falkor-V1/Kryo" },
    { 0x51, 0x801, "Kryo-V2" },
    { 0x51, 0x802, "Kryo-3XX-Gold" },
    { 0x51, 0x803, "Kryo-3XX-Silver" },
    { 0x51, 0x804, "Kryo-4XX-Gold" },
    { 0x51, 0x805, "Kryo-4XX-Silver" },
    { 0x51, 0xc00, "Falkor" },
    { 0x51, 0xc01, "Saphira" },

    { 0x53, 0x001, "Exynos-M1" },
    { 0x53, 0x002, "Exynos-M3" },
    { 0x53, 0x003, "Exynos-M4" },
    { 0x53, 0x004, "Exynos-M5" },

    { 0x56, 0x131, "Feroceon-88FR131" },
    { 0x56, 0x581, "PJ4/PJ4b" },
    { 0x56, 0x584, "PJ4B-MP" },

    { 0x61, 0x000, "Virtualized Apple Silicon" },
    { 0x61, 0x022, "Icestorm-M1" },
    { 0x61, 0x023, "Firestorm-M1" },
    { 0x61, 0x024, "Icestorm-M1-Pro" },
    { 0x61, 0x025, "Firestorm-M1-Pro" },
    { 0x61, 0x028, "Icestorm-M1-Max" },
    { 0x61, 0x029, "Firestorm-M1-Max" },
    { 0x61, 0x032, "Blizzard-M2" },
    { 0x61, 0x033, "Avalanche-M2" },
    { 0x61, 0x034, "Blizzard-M2-Pro" },
    { 0x61, 0x035, "Avalanche-M2-Pro" },
    { 0x61, 0x038, "Blizzard-M2-Max" },
    { 0x61, 0x039, "Avalanche-M2-Max" },
    { 0x61, 0x048, "Sawtooth-M3-Max" },
    { 0x61, 0x049, "Everest-M3-Max" },

    { 0x6d, 0xd49, "Azure-Cobalt-100" },

    { 0x70, 0x303, "FTC310" },
    { 0x70, 0x660, "FTC660" },
    { 0x70, 0x661, "FTC661" },
    { 0x70, 0x662, "FTC662" },
    { 0x70, 0x663, "FTC663" },
    { 0x70, 0x664, "FTC664" },
    { 0x70, 0x862, "FTC862" },

    { 0xc0, 0xac3, "Ampere-1" },
    { 0xc0, 0xac4, "Ampere-1a" },
});

// The "CPU implementer" as /proc/cpuinfo writes it
static constexpr auto arm_implementers = std::to_array<code_name_t>({
    { "0x41", "ARM" },
    { "0x42", "Broadcom" },
    { "0x43", "Cavium" },
    { "0x46", "Fujitsu" },
    { "0x48", "HiSilicon" },
    { "0x4e", "NVIDIA" },
    { "0x50", "APM" },
    { "0x51", "Qualcomm" },
    { "0x53", "Samsung" },
    { "0x56", "Marvell" },
    { "0x61", "Apple" },
    { "0x6d", "Microsoft" },
    { "0x70", "Phytium" },
    { "0xc0", "Ampere" },
});

// The device tree's vendor prefixes that aren't the vendor's name in lowercase
static constexpr auto soc_vendors = std::to_array<code_name_t>({
    { "amd", "AMD" },
    { "brcm", "Broadcom" },
    { "fsl", "NXP" },
    { "hisilicon", "HiSilicon" },
    { "mediatek", "MediaTek" },
    { "nvidia", "NVIDIA" },
    { "nxp", "NXP" },
    { "qcom", "Qualcomm" },
    { "sifive", "SiFive" },
    { "spacemit", "SpacemiT" },
    { "starfive", "StarFive" },
    { "st", "STMicroelectronics" },
    { "thead", "T-Head" },
    { "ti", "TI" },
    { "xlnx", "Xilinx" },
});

// https://github.com/AsahiLinux/docs/blob/main/docs/hw/soc/soc-codenames.md
static constexpr auto soc_names = std::to_array<code_name_t>({
    { "t8103", "M1" },
    { "t6000", "M1 Pro" },
    { "t6001", "M1 Max" },
    { "t6002", "M1 Ultra" },
    { "t8112", "M2" },
    { "t6020", "M2 Pro" },
    { "t6021", "M2 Max" },
    { "t6022", "M2 Ultra" },
    { "t8122", "M3" },
    { "t6030", "M3 Pro" },
    { "t6031", "M3 Max" },
    { "t6034", "M3 Max" },
    { "t8132", "M4" },
    { "t6040", "M4 Pro" },
    { "t6041", "M4 Max" },
    { "sc7180", "Snapdragon 7c" },
    { "sc7280", "Snapdragon 7c+ Gen 3" },
    { "sc8180x", "Snapdragon 8cx Gen 2 5G" },
    { "sc8280xp", "Snapdragon 8cx Gen 3" },
});
// NOLINTEND(modernize-use-designated-initializers)

static std::string_view find_name(const std::span<const code_name_t> names, const std::string_view code)
{
    const auto it = std::ranges::find(names, code, &code_name_t::code);
    return it == names.end() ? std::string_view{} : it->name;
}

// The SoC in the device tree, whose "vendor,model" entries go from the board to the SoC. PCs and servers have none
static std::optional<soc_t> get_soc()
{
    const std::string&              compatible = read_by_syspath("/sys/firmware/devicetree/base/compatible");
    const std::vector<std::string>& entries    = split(compatible, '\0');
    for (const std::string& entry : entries | std::views::reverse)
    {
        const size_t comma = entry.find(',');
        if (comma == entry.npos || entry.ends_with("-platform") || entry.ends_with("-soc"))
            continue;

        std::string       vendor = entry.substr(0, comma);
        const std::string model  = entry.substr(comma + 1);
        // QEMU's "linux,dummy-virt"
        if (vendor.empty() || model.empty() || vendor == "linux")
            continue;

        if (const std::string_view name = find_name(soc_vendors, vendor); !name.empty())
            vendor = name;
        else
            vendor[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(vendor[0])));

        const std::string_view name = find_name(soc_names, model);
        return soc_t{ .vendor = vendor, .name = name.empty() ? str_toupper(model) : std::string(name) };
    }
    return std::nullopt;
}
#endif  // CF_LINUX

static void trim(char* str)
{
    if (!str)
        return;

    // Trim leading space
    char* p = str;
    while (isspace((unsigned char)*p))
        ++p;
    memmove(str, p, strlen(p) + 1);

    // Trim trailing space
    p = str + strlen(str) - 1;
    while (p >= str && isspace((unsigned char)*p))
        --p;
    p[1] = '\0';
}

static bool read_value(const char* name, size_t n, bool do_rewind, char* buf, size_t buf_size)
{
    if (!g_cpuinfo || !buf || !buf_size)
        return false;
    if (do_rewind && fseek(g_cpuinfo, 0, SEEK_SET) != 0)
        return false;

    char*  line  = nullptr;
    size_t len   = 0;
    bool   found = false;
    while (getline(&line, &len, g_cpuinfo) != -1)
    {
        if (strncmp(line, name, n) != 0)
            continue;

        char* colon = strchr(line, ':');
        if (!colon)
            continue;

        // Extract and trim value
        char* val = colon + 1;
        while (isspace((unsigned char)*val))
            ++val;
        trim(val);

        // Safe copy to buffer
        strncpy(buf, val, buf_size - 1);
        buf[buf_size - 1] = '\0';

        found = true;
        break;
    }

    free(line);
    return found;
}

#if CF_LINUX
// The kinds of cores of an ARM CPU, e.g. "Cortex-A53+Cortex-A73"
static std::string get_arm_cores()
{
    if (!g_cpuinfo || fseek(g_cpuinfo, 0, SEEK_SET) != 0)
        return "";

    std::vector<std::string> names;
    std::uint32_t            implementer = 0;
    char*                    line        = nullptr;
    size_t                   len         = 0;
    while (getline(&line, &len, g_cpuinfo) != -1)
    {
        const char* colon = strchr(line, ':');
        if (!colon)
            continue;

        const auto value = static_cast<std::uint32_t>(std::strtoul(colon + 1, nullptr, 16));
        if (strncmp(line, "CPU implementer", "CPU implementer"_len) == 0)
            implementer = value;
        if (strncmp(line, "CPU part", "CPU part"_len) != 0)
            continue;

        const auto core = std::ranges::find_if(
            arm_cores, [&](const arm_core_t& c) { return c.implementer == implementer && c.part == value; });
        const std::string& name = core != arm_cores.end() ? std::string(core->name)
                                                          : fmt::format("ARM core {:#04x}:{:#05x}", implementer, value);
        if (std::ranges::find(names, name) == names.end())
            names.push_back(name);
    }
    free(line);
    return fmt::to_string(fmt::join(names, "+"));
}

// "rv64gch" from "rv64imafdch_zicsr_zifencei"
static std::string shorten_riscv_isa(std::string isa)
{
    isa.erase(std::min(isa.find('_'), isa.size()));
    if (const size_t pos = isa.find("imafd"); pos != isa.npos)
        isa.replace(pos, "imafd"_len, "g");
    return isa;
}

// The CPU name where /proc/cpuinfo has no useful "model name", which is everywhere but on x86
static std::string get_non_x86_cpu_name()
{
    std::array<char, 4096> value;
    // POWER, e.g. "POWER9 (architected), altivec supported"
    if (read_value("cpu\t", "cpu\t"_len, true, value.data(), value.size()))
    {
        const std::string name = value.data();
        return name.substr(0, name.find(','));
    }
    // LoongArch
    if (read_value("Model Name", "Model Name"_len, true, value.data(), value.size()))
        return value.data();
    // s390x, "processor 0: version = FF,  identification = 29AA14,  machine = 2817"
    if (read_value("processor ", "processor "_len, true, value.data(), value.size()))
        if (const char* machine = strstr(value.data(), "machine = "))
            return fmt::format("Machine {}", machine + "machine = "_len);

    if (const std::optional<soc_t>& soc = get_soc())
        return soc->vendor + " " + soc->name;

    if (const std::string& cores = get_arm_cores(); !cores.empty())
        return cores;

    // RISC-V
    std::string name;
    if (read_value("uarch", "uarch"_len, true, value.data(), value.size()))
        name = value.data();
    if (read_value("isa\t", "isa\t"_len, true, value.data(), value.size()))
        name += (name.empty() ? "" : " ") + shorten_riscv_isa(value.data());
    return name;
}
#endif

MODFUNC2(float, cpu_temp)
{
    for (const auto& dir : fs::directory_iterator{ "/sys/class/hwmon/" })
    {
        const std::string& name = read_by_syspath((dir.path() / "name").c_str());
        debug("name = {}", name);
        if (name != "cpu" && name != "k10temp" && name != "coretemp")
            continue;

        const std::string& temp_file = (access((dir.path() / "temp1_input").string().c_str(), F_OK) != 0)
                                           ? dir.path() / "device/temp1_input"
                                           : dir.path() / "temp1_input";
        if (access(temp_file.c_str(), F_OK) != 0)
            continue;

        const std::string& temp = read_by_syspath(temp_file.c_str());
        if (temp == UNKNOWN)
            continue;

        const float ret = std::strtof(temp.c_str(), nullptr);
        debug("cpu temp ret = {}", ret);

        return Ok(ret / 1000.0f);
    }
    return Err("no cpu, k10temp or coretemp sensor in /sys/class/hwmon/");
}

#if CF_ANDROID
MODFUNC(android_cpu_model_name)
{
    std::string model = get_android_property("ro.soc.model");
    if (model.empty())
        model = get_android_property("ro.mediatek.platform");
    if (model.empty())
        return Err("no SoC model in the Android properties");

    return Ok(model);
}

MODFUNC(android_cpu_vendor)
{
    const std::string& vendor = get_android_property("ro.soc.manufacturer");
    if (!vendor.empty())
        return Ok(vendor);
    if (!get_android_property("ro.mediatek.platform").empty())
        return Ok("MediaTek");

    return Err("no SoC vendor in the Android properties");
}
#endif

MODFUNC(cpu_name_full)
{
    std::array<char, 4096> name;
#if CF_LINUX
    const bool found = read_value("model name", "model name"_len, true, name.data(), name.size());
    // 32-bit ARM's is only the architecture, "ARMv7 Processor rev 3 (v7l)"
    if (!found || strncmp(name.data(), "ARMv", "ARMv"_len) == 0)
    {
        if (const std::string& other = get_non_x86_cpu_name(); !other.empty())
            return Ok(other);
        if (!found)
            return Err("no CPU name in /proc/cpuinfo or the device tree");
    }
#elif CF_ANDROID
    if (!read_value("model name", "model name"_len, true, name.data(), name.size()))
    {
        const auto& model = android_cpu_model_name(nullptr);
        if (!model.ok())
        {
            // Before Android 12 there's no ro.soc.model
            if (!read_value("Hardware", "Hardware"_len, true, name.data(), name.size()))
                return Err("no SoC model in the Android properties or /proc/cpuinfo");
            return Ok(name.data());
        }

        const std::string& model_name = model.get();
        const auto&        soc_vendor = android_cpu_vendor(nullptr);
        if (!soc_vendor.ok())
            return Ok(model_name);

        const std::string& vendor = shorten_vendor_name(soc_vendor.get());
        if (vendor == "Qualcomm")
            return Ok(fmt::format("{} {} [{}]", vendor, detect_qualcomm(model_name), model_name));
        if (vendor == "Samsung")
            return Ok(fmt::format("{} {} [{}]", vendor, detect_exynos(model_name), model_name));
        if (vendor == "MediaTek")
            return Ok(fmt::format("{} {} [{}]", vendor, detect_mediatek(model_name), model_name));
        return Ok(vendor + " " + model_name);
    }
#endif
    return Ok(name.data());
}

MODFUNC(cpu_name)
{
    std::string name = TRY_GET(cpu_name_full(cb_info));
    // sometimes /proc/cpuinfo at model name
    // the name will contain the min freq
    // happens on intel cpus especially
    if (const size_t at = name.rfind('@'); at != std::string::npos)
    {
        name.erase(at);
        strip(name);
    }
    return Ok(name);
}

MODFUNC(cpu_vendor)
{
#if CF_ANDROID
    return android_cpu_vendor(cb_info);
#else
    std::array<char, 64> vendor;
    if (read_value("vendor_id", "vendor_id"_len, true, vendor.data(), vendor.size()))
        return Ok(vendor.data());
    if (const std::optional<soc_t>& soc = get_soc())
        return Ok(soc->vendor);
    if (read_value("CPU implementer", "CPU implementer"_len, true, vendor.data(), vendor.size()))
        if (const std::string_view name = find_name(arm_implementers, vendor.data()); !name.empty())
            return Ok(std::string(name));
    return Err("no CPU vendor in /proc/cpuinfo or the device tree");
#endif
}

MODFUNC(cpu_nproc)
{
    if (!g_cpuinfo)
        return Err("/proc/cpuinfo couldn't be opened");

    unsigned int nproc = 0;
    if (fseek(g_cpuinfo, 0, SEEK_SET) != 0)
        return Err("/proc/cpuinfo couldn't be rewound");

    char*  line = nullptr;
    size_t len  = 0;
    while (getline(&line, &len, g_cpuinfo) != -1)
    {
        if (strncmp(line, "processor", "processor"_len) == 0)
            nproc++;
    }
    free(line);
    return Ok(fmt::to_string(nproc));
}

// The highest (or lowest) frequency in a cpufreq file, in GHz. Cores can differ, each kind has its policy folder
static Result<std::string> read_freq(const char* file, const bool lowest = false)
{
    std::optional<std::uint64_t> freq;
    std::error_code              ec;
    for (const auto& dir : fs::directory_iterator{ "/sys/devices/system/cpu/cpufreq", ec })
    {
        const std::optional<std::uint64_t> value =
            str_to_num<std::uint64_t>(read_by_syspath((dir.path() / file).c_str()));
        if (value && (!freq || (lowest ? *value < *freq : *value > *freq)))
            freq = value;
    }

    if (!freq)
        return Err("no {} in /sys/devices/system/cpu/cpufreq", file);
    return Ok(fmt::format("{:.2f}", static_cast<double>(*freq) / 1000000));
}

MODFUNC(cpu_freq_cur)
{
    // Only cpu0's, since the highest of all cores is nearly always close to the maximum
    const std::optional<std::uint64_t> freq =
        str_to_num<std::uint64_t>(read_by_syspath("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq"));
    if (!freq)
        return Err("no scaling_cur_freq in /sys/devices/system/cpu/cpu0/cpufreq");
    return Ok(fmt::format("{:.2f}", static_cast<double>(*freq) / 1000000));
}

MODFUNC(cpu_freq_max)
{
    return read_freq("scaling_max_freq");
}

MODFUNC(cpu_freq_min)
{
    return read_freq("scaling_min_freq", true);
}

MODFUNC(cpu_freq_bios)
{
    return read_freq("bios_limit");
}
