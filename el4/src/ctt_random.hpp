// File ctt_random.hpp -- random draws of the CB-CTT port.
//
// EasyLocal 4 passes an RNG to every member that draws random numbers. The
// solver code draws through ctt::rnd::uniform<T>(rng, a, b), which behaves in
// one of two ways:
//
//  - with any std::uniform_random_bit_generator (e.g. std::mt19937_64, the
//    "native" mode) it uses the standard distributions on that generator;
//
//  - with El3CompatRng (the "compat" mode used by the audit) it reproduces
//    *exactly* the draws of EasyLocal++ 3's Random class (utils/random.hh of
//    easylocal-3, branch no_output): three engines seeded with the same seed,
//    integers up to 65535 drawn from g16, larger ones from g32, reals from g64.
//    El3CompatRng is itself a uniform_random_bit_generator backed by g64, so
//    that the reals drawn by EasyLocal 4 itself (the Metropolis test, the
//    choice of the child of a neighborhood union) come from the same stream
//    as in EasyLocal++ 3.
//
// With the compat RNG, the EL4 port replays the search trajectory of the
// original EL3 solver draw by draw (see audit/cb-ctt/README.md).
#ifndef CTT_RANDOM_HPP
#define CTT_RANDOM_HPP

#include <cstdint>
#include <limits>
#include <random>
#include <type_traits>
#include <utility>

namespace ctt
{

class El3CompatRng
{
public:
    using g16_type = std::linear_congruential_engine<std::uint_fast32_t, 48271, 0, 2147483647>;
    using g32_type = std::linear_congruential_engine<std::uint_fast32_t, 48271, 0, 2147483647>;
    using g64_type = std::linear_congruential_engine<std::uint_fast64_t, 6364136223846793005ULL,
                                                     1442695040888963407ULL, 0>;
    using result_type = g64_type::result_type;

    explicit El3CompatRng(unsigned seed = 1u) { this->seed(seed); }

    // As Random::SetSeed of EasyLocal++ 3 (a zero seed becomes 1).
    void seed(unsigned seed)
    {
        seed_ = seed ? seed : 1u;
        g16.seed(static_cast<g16_type::result_type>(seed_));
        g32.seed(static_cast<g32_type::result_type>(seed_));
        g64.seed(static_cast<g64_type::result_type>(seed_));
    }
    unsigned seed() const { return seed_; }

    static constexpr result_type min() { return g64_type::min(); }
    static constexpr result_type max() { return g64_type::max(); }
    result_type operator()() { return g64(); }

    g16_type g16;
    g32_type g32;
    g64_type g64;

private:
    unsigned seed_ = 1u;
};

namespace rnd
{

template<class RNG>
inline constexpr bool is_el3_compat = std::is_same_v<std::remove_cvref_t<RNG>, El3CompatRng>;

// A uniform integer in [a, b] or a uniform real in [a, b).
template<class T, class RNG>
T uniform(RNG& rng, T a, T b)
{
    if (b < a)
        std::swap(a, b);
    if constexpr (std::is_integral_v<T>)
    {
        static_assert(std::is_unsigned_v<T>, "the CB-CTT solver draws unsigned integers only");
        std::uniform_int_distribution<T> d(a, b);
        if constexpr (is_el3_compat<RNG>)
        {
            if (b <= static_cast<T>(std::numeric_limits<std::uint16_t>::max()))
                return d(rng.g16);
            else if (b <= static_cast<T>(std::numeric_limits<std::uint32_t>::max()))
                return d(rng.g32);
            else
                return d(rng.g64);
        }
        else
            return d(rng);
    }
    else
    {
        std::uniform_real_distribution<T> d(a, b);
        if constexpr (is_el3_compat<RNG>)
            return d(rng.g64);
        else
            return d(rng);
    }
}

} // namespace rnd
} // namespace ctt

#endif
