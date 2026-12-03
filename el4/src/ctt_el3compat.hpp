// File ctt_el3compat.hpp -- EasyLocal++ 3 semantics as EasyLocal 4 policies.
//
// Used only by the "compat" mode of the CB-CTT port, whose purpose is the
// audit of the port: with these policies and El3CompatRng (ctt_random.hpp),
// the EL4 program makes the same random draws, in the same order, and takes
// the same decisions as the original EL3 program, so that for the same seed
// both must end with the same solution after the same number of evaluations.
//
//  - El3Schedule: the temperature schedule of EL3 SimulatedAnnealing with
//    max_evaluations and neighbors_accepted_ratio (runners/simulatedannealing.hh
//    of easylocal-3), including its integer arithmetic and its stop as soon as
//    the temperature reaches min_temperature. (EL4's temperature::Hybrid is the
//    same schedule, but it ends only when the budget is spent.)
//  - El3Metropolis: the acceptance test of EL3, `delta < -T log(max(U, eps))`
//    with EL3's floating-point LessThan, instead of EL4's `U < exp(-delta/T)`.
//  - El3HillClimbing: EL3 HillClimbing (each iteration samples up to 10 random
//    moves and takes the first non-worsening one; budget and idle iterations
//    counted as in EL3; it returns the best solution, not the current one).
#ifndef CTT_EL3COMPAT_HPP
#define CTT_EL3COMPAT_HPP

#include "ctt_random.hpp"

#include <easylocal/config/parameter_set.hpp>
#include <easylocal/runners/detail/context_concepts.hpp>
#include <easylocal/runners/requirements.hpp>
#include <easylocal/runners/search_run.hpp>
#include <easylocal/utils/limit.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <random>
#include <tuple>

namespace ctt::el3
{

// EL3 utils/types.hh: LessThan for floating-point values.
inline bool less_than(double a, double b)
{
  return (b - a) > (std::max(std::abs(a), std::abs(b)) * std::numeric_limits<double>::epsilon());
}

struct El3ScheduleParameters
{
  easylocal::parameter<double, "start_temperature"> start_temperature{};
  easylocal::parameter<double, "min_temperature"> min_temperature{};
  easylocal::parameter<double, "cooling_rate"> cooling_rate{};
  easylocal::parameter<double, "neighbors_accepted_ratio"> neighbors_accepted_ratio{1.0};
  easylocal::parameter<std::size_t, "max_evaluations"> max_evaluations{};

  static consteval auto parameter_schema()
  {
    namespace config = easylocal::config;
    return config::fields(
        config::field<&El3ScheduleParameters::start_temperature>(
            "Starting temperature", config::range(0.0, easylocal::unlimited).open()),
        config::field<&El3ScheduleParameters::min_temperature>(
            "Final temperature", config::range(0.0, easylocal::unlimited).open()),
        config::field<&El3ScheduleParameters::cooling_rate>(
            "Cooling rate", config::range(0.0, 1.0).open()),
        config::field<&El3ScheduleParameters::neighbors_accepted_ratio>(
            "Ratio of neighbors accepted", config::range(0.0, 1.0).open_low()),
        config::field<&El3ScheduleParameters::max_evaluations>(
            "Maximum number of evaluations", config::range(1, easylocal::unlimited)));
  }
  easylocal::config::validation_result validate() const noexcept { return easylocal::config::check_schema(*this); }
};

class El3Schedule
{
public:
  using parameters_type = El3ScheduleParameters;

  explicit El3Schedule(const El3ScheduleParameters& p) : p_{p} { reset(); }

  // EL3 SimulatedAnnealing::InitializeRun (compute_start_temperature = false,
  // max_evaluations set, neighbors_accepted_ratio set).
  void reset() noexcept
  {
    temperature_ = p_.start_temperature;
    const double temperature_range = temperature_ / p_.min_temperature;
    total_number_of_temperatures_ = static_cast<unsigned>(std::ceil(-std::log(temperature_range) / std::log(p_.cooling_rate.value())));
    initial_max_neighbors_sampled_ = static_cast<unsigned>(p_.max_evaluations / total_number_of_temperatures_);
    current_max_neighbors_sampled_ = initial_max_neighbors_sampled_;
    initial_max_neighbors_accepted_ = static_cast<unsigned>(initial_max_neighbors_sampled_ * p_.neighbors_accepted_ratio);
    neighbors_sampled_ = 0;
    neighbors_accepted_ = 0;
    number_of_temperatures_ = 1;
    evaluations_ = 0;
  }

  double temperature() const noexcept { return temperature_; }

  // EL3: SelectMove (one evaluation, one sample), CompleteMove (one acceptance)
  // and CompleteIteration (the cooling).
  void on_iteration(bool accepted) noexcept
  {
    ++evaluations_;
    ++neighbors_sampled_;
    if (accepted)
      ++neighbors_accepted_;
    if (neighbors_sampled_ >= current_max_neighbors_sampled_ || neighbors_accepted_ >= initial_max_neighbors_accepted_)
      apply_cooling();
  }

  // EL3: MaxEvaluationsExpired() || StopCriterion() (temperature <= min_temperature)
  bool finished() const noexcept
  {
    return evaluations_ >= p_.max_evaluations || temperature_ <= p_.min_temperature;
  }

  unsigned long evaluations() const noexcept { return evaluations_; }

private:
  void apply_cooling() noexcept
  {
    residual_temperatures_ = total_number_of_temperatures_ - number_of_temperatures_;
    if (neighbors_sampled_ < current_max_neighbors_sampled_ && residual_temperatures_ > 0)
    { // we have saved some iterations thanks to the cut-off: they are
      // redistributed to the remaining temperatures
      residual_iterations_ = p_.max_evaluations - evaluations_;
      current_max_neighbors_sampled_ = residual_iterations_ / residual_temperatures_;
    }
    temperature_ *= p_.cooling_rate;
    number_of_temperatures_++;
    neighbors_sampled_ = 0;
    neighbors_accepted_ = 0;
  }

  El3ScheduleParameters p_;
  double temperature_{};
  unsigned initial_max_neighbors_sampled_{}, initial_max_neighbors_accepted_{};
  unsigned current_max_neighbors_sampled_{};
  std::size_t neighbors_sampled_{}, neighbors_accepted_{};
  unsigned residual_temperatures_{};
  unsigned long residual_iterations_{};
  int number_of_temperatures_{};
  int total_number_of_temperatures_{};
  unsigned long evaluations_{};
};

// EL3 SimulatedAnnealing::SelectMove + MetropolisCriterion, on integer costs.
struct El3Metropolis
{
  template<class RNG>
  bool accept(int candidate, int current, double temperature, RNG& rng) const
  {
    const int delta = candidate - current;
    if (delta <= 0)
      return true;
    return less_than(static_cast<double>(delta),
                     -temperature * std::log(std::max(rnd::uniform<double>(rng, 0.0, 1.0), std::numeric_limits<double>::epsilon())));
  }
};

struct El3HillClimbingParameters
{
  easylocal::parameter<easylocal::limit, "max_idle_iterations"> max_idle_iterations{};
  easylocal::parameter<easylocal::limit, "max_evaluations"> max_evaluations{easylocal::unlimited};

  static consteval auto parameter_schema()
  {
    namespace config = easylocal::config;
    return config::fields(
        config::field<&El3HillClimbingParameters::max_idle_iterations>(
            "Maximum number of iterations (of up to 10 samples) without improvement of the best",
            config::range(1, easylocal::unlimited)),
        config::field<&El3HillClimbingParameters::max_evaluations>(
            "Maximum number of evaluations (EL3: checked at the start of an iteration)",
            config::range(0, easylocal::unlimited)));
  }
  constexpr easylocal::config::validation_result validate() const noexcept { return easylocal::config::check_schema(*this); }
};

class El3HillClimbing
{
public:
  using parameters_type = El3HillClimbingParameters;
  using search_requirements = easylocal::runners::requirements<
      easylocal::runners::needs::random_moves,
      easylocal::runners::needs::strict_improvement>;

  explicit El3HillClimbing(const El3HillClimbingParameters& p) : p_{easylocal::config::require_valid(p)} {}

  template<class Run, std::uniform_random_bit_generator RNG>
  auto run(Run& run, typename Run::solution_type solution, RNG& rng) const
  {
    const std::size_t samples = 10; // EL3 HillClimbing::SelectMove
    auto current = run.start(solution);
    // EL3 counts the evaluations of the moves only (EL4 also the start)
    std::size_t evaluations = 0, iteration = 0, iteration_of_best = 0;
    auto best_solution = solution;
    auto best_cost = current.cost();
    const std::size_t max_evaluations = p_.max_evaluations.value().is_unlimited()
        ? std::numeric_limits<std::size_t>::max() : static_cast<std::size_t>(p_.max_evaluations.value());
    const std::size_t max_idle = p_.max_idle_iterations.value().is_unlimited()
        ? std::numeric_limits<std::size_t>::max() : static_cast<std::size_t>(p_.max_idle_iterations.value());
    // EL3 Runner::Go: MaxEvaluationsExpired, StopCriterion (idle or evaluations), LowerBoundReached (cost == 0)
    while (evaluations < max_evaluations && iteration - iteration_of_best < max_idle
           && !(current.cost() == 0) && !run.should_stop())
    {
      ++iteration;
      run.next_iteration();
      std::size_t sampled = 0;
      bool found = false;
      std::optional<typename Run::move_type> move;
      while (sampled < samples)
      { // EL3 NeighborhoodExplorer::RandomFirst
        move = run.random_move(solution, rng);
        auto candidate = run.evaluate_move(solution, current, *move);
        ++sampled;
        if (candidate.cost() - current.cost() <= 0)
        {
          run.commit(solution, current, std::move(candidate), *move);
          found = true;
          break;
        }
      }
      evaluations += sampled;
      if (found && current.cost() < best_cost) // EL3 MoveRunner::UpdateBestState
      {
        best_solution = solution;
        best_cost = current.cost();
        iteration_of_best = iteration;
      }
    }
    return run.finish(std::move(best_solution), best_cost);
  }

private:
  El3HillClimbingParameters p_;
};

} // namespace ctt::el3

#endif
