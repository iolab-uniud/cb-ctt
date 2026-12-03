// File ctt_main.cpp -- EasyLocal 4 port of CTT_Main.cc (iolab-uniud/cb-ctt).
//
// The solution method is the one of the original (BHC-KSA):
//   1. Hill Climbing on the conflicts only, from a random timetable, with the
//      union of MoveLecture and SwapLectures, repeated (up to 20 times, 120 s)
//      until the timetable is feasible;
//   2. Hill Climbing on the whole cost (conflicts as hard) with the same union;
//   3. Simulated Annealing with the Kick neighborhood on the soft cost (the
//      Kick never creates conflicts).
//
// Two modes:
//   --main::mode compat  (default) EasyLocal++ 3 semantics as EL4 policies and
//                        the EL3-compatible RNG (ctt_el3compat.hpp,
//                        ctt_random.hpp): same seed => same trajectory as the
//                        original program. This is the mode of the audit.
//   --main::mode native  the stock EL4 algorithms (HillClimbing,
//                        SimulatedAnnealing<temperature::Hybrid> with the
//                        Metropolis acceptance) and std::mt19937_64.
//
// The command line keeps the option names of the original, so that the same
// experiment scripts drive both programs; the output (standard output, or
// --main::output_file and its one-line summary) has the same format.
#include "ctt_el3compat.hpp"
#include "ctt_helpers.hpp"
#include "ctt_kick.hpp"

#include <easylocal/cost.hpp>
#include <easylocal/helpers.hpp>
#include <easylocal/runners.hpp>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

namespace el = easylocal;
namespace runners = easylocal::runners;
using namespace ctt;

namespace
{

struct Options
{
  std::string instance, method = "BHC-KSA", output_file, mode = "compat";
  std::optional<unsigned> seed;
  std::optional<unsigned long> virtual_timeout;
  bool irace = false;
  double swap_rate = 0.43;
  KickBiases biases;
  double start_temperature = 5.394, min_temperature = 0.069, cooling_rate = 0.988, neighbors_accepted_ratio = 0.133;
  unsigned long max_evaluations = 200000000UL;
  bool check = false; // EL4 port: validate the final solution and its cost by full evaluation
};

Options parse(int argc, char* argv[])
{
  Options o;
  std::map<std::string, std::string> values;
  for (int i = 1; i < argc; ++i)
  {
    std::string key = argv[i];
    if (key.rfind("--", 0) != 0)
      throw std::invalid_argument("unexpected argument " + key);
    key = key.substr(2);
    std::string value;
    if (auto eq = key.find('='); eq != std::string::npos)
    {
      value = key.substr(eq + 1);
      key = key.substr(0, eq);
    }
    else if (key == "main::irace-enable" || key == "main::irace-disable" || key == "main::check")
      value = "";
    else if (i + 1 < argc)
      value = argv[++i];
    else
      throw std::invalid_argument("missing value for --" + key);
    values[key] = value;
  }
  auto get = [&](const std::string& k) -> std::optional<std::string> {
    auto it = values.find(k);
    if (it == values.end())
      return std::nullopt;
    auto v = it->second;
    values.erase(it);
    return v;
  };
  if (auto v = get("main::instance")) o.instance = *v;
  if (auto v = get("main::method")) o.method = *v;
  if (auto v = get("main::mode")) o.mode = *v;
  if (auto v = get("main::seed")) o.seed = std::stoul(*v);
  if (auto v = get("main::output_file")) o.output_file = *v;
  if (auto v = get("main::virtual_timeout")) o.virtual_timeout = std::stoul(*v);
  if (auto v = get("main::irace")) o.irace = (*v == "1" || *v == "true");
  if (get("main::irace-enable")) o.irace = true;
  if (get("main::irace-disable")) o.irace = false;
  if (get("main::check")) o.check = true;
  if (auto v = get("main::swap_rate")) o.swap_rate = std::stod(*v);
  if (auto v = get("main::mwd_bias")) o.biases.min_working_days_bias = std::stod(*v);
  if (auto v = get("main::critical_course_bias")) o.biases.critical_course_bias = std::stod(*v);
  if (auto v = get("main::critical_course_threshold")) o.biases.critical_course_threshold = std::stoul(*v);
  if (auto v = get("main::stability_bias")) o.biases.stability_bias = std::stod(*v);
  if (auto v = get("main::swap_bias")) o.biases.swap_bias = std::stod(*v);
  get("main::capacity_bias");      // parsed for compatibility, no effect (ENHANCED)
  get("main::adequate_room_bias"); // parsed for compatibility, no effect (ENHANCED)
  if (auto v = get("KSA::start_temperature")) o.start_temperature = std::stod(*v);
  if (auto v = get("KSA::min_temperature")) o.min_temperature = std::stod(*v);
  if (auto v = get("KSA::cooling_rate")) o.cooling_rate = std::stod(*v);
  if (auto v = get("KSA::neighbors_accepted_ratio")) o.neighbors_accepted_ratio = std::stod(*v);
  if (auto v = get("KSA::max_evaluations")) o.max_evaluations = std::stoul(*v);
  if (!values.empty())
    throw std::invalid_argument("unknown option --" + values.begin()->first);
  if (o.instance.empty())
    throw std::invalid_argument("--main::instance option must always be set");
  if (o.method != "BHC-KSA")
    throw std::invalid_argument("unrecognized method " + o.method + " (the port supports BHC-KSA)");
  if (o.mode != "compat" && o.mode != "native")
    throw std::invalid_argument("--main::mode must be compat or native");
  return o;
}

unsigned long GetNumberIterations(unsigned long timeout, const string& instance)
{ // for virtual timeout (ENHANCED table of the original)
  std::map<std::string, unsigned long> it_per_sec = {
    {"DDS1", 748294}, {"DDS2", 492422}, {"DDS4", 1651716}, {"DDS5", 1804825}, {"DDS6", 1600069}, {"DDS7", 843276},
    {"EA01", 1022441}, {"EA02", 865362}, {"EA03", 1902996}, {"EA04", 2500426}, {"EA05", 452025}, {"EA06", 708968},
    {"EA07", 1155458}, {"EA08", 450460}, {"EA09", 1408378}, {"EA10", 1579900}, {"EA11", 883086}, {"EA12", 970555},
    {"EA13", 1434073}, {"EA14", 1182213}, {"EA15", 914375}, {"EA16", 979820}, {"EA17", 1237162}, {"EA18", 1412579},
    {"EA19", 1398562}, {"EA20", 2800685}, {"EA22", 1547029}, {"EA23", 1466421},
    {"UP-FCEA-DCE-AS2017", 97789}, {"UP-FCEA-DCE-SS2018", 252327}, {"UP-FECE-SS2018", 949051}, {"UP-FME-AS2017", 551744}, {"UP-FME-SS2018", 1529373},
    {"UUMCAS_A131", 799770},
    {"Udine1", 1270513}, {"Udine2", 1689408}, {"Udine3", 1620400}, {"Udine4", 1897947}, {"Udine5", 1722476},
    {"Udine6", 1687135}, {"Udine7", 1773103}, {"Udine8", 1658731}, {"Udine9", 1398431},
    {"comp01", 1496911}, {"comp02", 1176664}, {"comp03", 1291808}, {"comp04", 1870832}, {"comp05", 747502}, {"comp06", 1450577},
    {"comp07", 1333562}, {"comp08", 1832795}, {"comp09", 1452790}, {"comp10", 1488435}, {"comp12", 969778}, {"comp13", 1735325},
    {"comp14", 1756556}, {"comp16", 1618852}, {"comp17", 1538738}, {"comp18", 1881648}, {"comp19", 1186648}, {"comp20", 1203834}, {"comp21", 1330230},
    {"test1", 1413305}, {"test2", 1543635}, {"test3", 1063541}, {"test4", 945543},
    {"erlangen2011_2", 828887}, {"erlangen2012_1", 609336}, {"erlangen2012_2", 564431}, {"erlangen2013_1", 577208}, {"erlangen2013_2", 580749}, {"erlangen2014_1", 576256}};
  auto it = it_per_sec.find(instance);
  if (it == it_per_sec.end())
    throw std::invalid_argument("GetNumberIterations: unknown instance '" + instance + "'");
  return timeout * it->second;
}

double seconds_since(std::chrono::steady_clock::time_point start)
{
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// The recipes. The weights are those of CTT_Main.cc: RoomCapacity 1,
// MinWorkingDays 5, IsolatedLectures 2, RoomStability 1; in compat mode the
// conflicts are hard with EL3's HARD_WEIGHT 1000 in a weighted sum, in native
// mode they are the hard level of cost::hard_soft.
auto move_or_swap(double swap_rate)
{
  return el::neighborhood_union(
             el::neighborhood<TT_MoveLectureNeighborhoodExplorer>()
                 | el::delta<Conflicts, MoveLectureDeltaConflicts>()
                 | el::delta<RoomCapacity, MoveLectureDeltaRoomCapacity>()
                 | el::delta<MinWorkingDays, MoveLectureDeltaMinWorkingDays>()
                 | el::delta<IsolatedLectures, MoveLectureDeltaIsolatedLectures>()
                 | el::delta<RoomStability, MoveLectureDeltaRoomStability>(),
             el::neighborhood<TT_SwapLecturesNeighborhoodExplorer>()
                 | el::delta<Conflicts, SwapLecturesDeltaConflicts>()
                 | el::delta<RoomCapacity, SwapLecturesDeltaRoomCapacity>()
                 | el::delta<MinWorkingDays, SwapLecturesDeltaMinWorkingDays>()
                 | el::delta<IsolatedLectures, SwapLecturesDeltaIsolatedLectures>()
                 | el::delta<RoomStability, SwapLecturesDeltaRoomStability>())
      | el::random_biases(1 - swap_rate, swap_rate);
}

// The same union for the first stage, whose cost is the conflicts alone.
auto move_or_swap_hard(double swap_rate)
{
  return el::neighborhood_union(
             el::neighborhood<TT_MoveLectureNeighborhoodExplorer>()
                 | el::delta<Conflicts, MoveLectureDeltaConflicts>(),
             el::neighborhood<TT_SwapLecturesNeighborhoodExplorer>()
                 | el::delta<Conflicts, SwapLecturesDeltaConflicts>())
      | el::random_biases(1 - swap_rate, swap_rate);
}

auto soft_cost()
{
  return el::cost::sum(
      el::component<RoomCapacity>(),
      el::component<MinWorkingDays>() * static_cast<int>(Faculty::MIN_WORKING_DAYS_COST),
      el::component<IsolatedLectures>() * static_cast<int>(Faculty::ISOLATED_LECTURES_COST),
      el::component<RoomStability>() * static_cast<int>(Faculty::STABILITY_COST));
}

auto kick(const KickBiases& biases)
{
  return el::neighborhood<TT_KickNeighborhoodExplorer>(biases)
      | el::delta<RoomCapacity, KickDeltaRoomCapacity>()
      | el::delta<MinWorkingDays, KickDeltaMinWorkingDays>()
      | el::delta<IsolatedLectures, KickDeltaIsolatedLectures>()
      | el::delta<RoomStability, KickDeltaRoomStability>();
}

struct Outcome
{
  TT_State solution;
  int violations_s1;       // conflicts after the initial solution procedure
  double time_s1;          // its running time
  double time_sa;          // running time of the annealing
  unsigned long sa_iterations;
  unsigned long evaluations; // all stages
};

template<class RNG, class HardRunner, class FullRunner, class SaRunner, class Target>
Outcome solve(const Faculty& in, RNG& rng, const HardRunner& hc_hard, const FullRunner& hc_full, const SaRunner& sa,
              Target hard_target, Target sa_target)
{
  // InitialSolution of CTT_Main.cc: run solverH until it finds a feasible
  // solution (up to MAX_REPETITIONS and TIMEOUT), then run solver
  const int MAX_REPETITIONS = 20;
  const double TIMEOUT = 120.0;
  int repetitions = 0;
  double time = 0.0;
  unsigned long evaluations = 0;
  auto start = std::chrono::steady_clock::now();
  auto hard_bound = hc_hard.bind(in);
  auto result_h = hard_bound.run(hard_bound.random_solution(rng), rng, hard_target);
  evaluations += result_h.evaluations;
  repetitions++;
  time = seconds_since(start);
  while (Conflicts(in).evaluate(result_h.solution) > 0 && repetitions < MAX_REPETITIONS && time < TIMEOUT)
  {
    result_h = hard_bound.run(hard_bound.random_solution(rng), rng, hard_target);
    evaluations += result_h.evaluations;
    repetitions++;
    time = seconds_since(start);
  }
  if (Conflicts(in).evaluate(result_h.solution) != 0)
    throw runtime_error("Initial solution procedure did not produce a feasible state");
  auto full_bound = hc_full.bind(in);
  auto result_f = full_bound.run(std::move(result_h.solution), rng);
  evaluations += result_f.evaluations;
  const double time_s1 = seconds_since(start);
  const int violations_s1 = Conflicts(in).evaluate(result_f.solution);

  auto sa_bound = sa.bind(in);
  auto sa_start = std::chrono::steady_clock::now();
  auto result_sa = sa_bound.run(std::move(result_f.solution), rng, sa_target);
  const double time_sa = seconds_since(sa_start);
  evaluations += result_sa.evaluations;
  return Outcome{std::move(result_sa.solution), violations_s1, time_s1, time_sa, result_sa.iterations, evaluations};
}

} // namespace

int main(int argc, char* argv[])
{
  try
  {
    Options o = parse(argc, argv);
    Faculty in = [&] {
      std::ifstream is(o.instance);
      if (!is)
        throw runtime_error("Cannot open instance file " + o.instance);
      return Faculty::read(is);
    }();

    if (in.TotalLectures() == in.Periods() * in.Rooms())
    { // if the occupation is 100%, only swaps are possible (happens only in instance test4)
      o.swap_rate = 1.0;
      o.biases.swap_bias = 1.0;
    }

    string instance_name = o.instance;
    instance_name = instance_name.substr(instance_name.find_last_of("/") + 1);
    instance_name = instance_name.substr(0, instance_name.find_last_of("."));
    if (o.virtual_timeout)
      o.max_evaluations = GetNumberIterations(*o.virtual_timeout, instance_name);

    unsigned initial_seed = o.seed ? *o.seed : std::random_device{}();
    Outcome outcome = [&] {
      const auto hc_hard_params = el3::El3HillClimbingParameters{.max_idle_iterations = 10000000UL, .max_evaluations = 10000000UL};
      if (o.mode == "compat")
      {
        El3CompatRng rng(initial_seed);
        initial_seed = rng.seed();
        auto hc_hard = el::make_runner<el3::El3HillClimbing>(hc_hard_params)
            | (el::solution_manager<TT_SolutionManager>() | el::component<Conflicts>())
            | move_or_swap_hard(o.swap_rate);
        auto hc_full = el::make_runner<el3::El3HillClimbing>(hc_hard_params)
            | (el::solution_manager<TT_SolutionManager>()
               | el::cost::sum(el::component<Conflicts>() * 1000,
                               el::component<RoomCapacity>(),
                               el::component<MinWorkingDays>() * static_cast<int>(Faculty::MIN_WORKING_DAYS_COST),
                               el::component<IsolatedLectures>() * static_cast<int>(Faculty::ISOLATED_LECTURES_COST),
                               el::component<RoomStability>() * static_cast<int>(Faculty::STABILITY_COST)))
            | move_or_swap(o.swap_rate);
        auto sa = el::make_runner<runners::SimulatedAnnealing<el3::El3Schedule, el3::El3Metropolis>>(
                      runners::SimulatedAnnealingParameters<el3::El3ScheduleParameters>{
                          .temperature = {.start_temperature = o.start_temperature,
                                          .min_temperature = o.min_temperature,
                                          .cooling_rate = o.cooling_rate,
                                          .neighbors_accepted_ratio = o.neighbors_accepted_ratio,
                                          .max_evaluations = o.max_evaluations}})
            | (el::solution_manager<TT_SolutionManager>() | soft_cost())
            | kick(o.biases);
        // EL3 stops each runner when its cost reaches 0 (LowerBoundReached)
        return solve(in, rng, hc_hard, hc_full, sa, el::stop_at(0), el::stop_at(0));
      }
      else
      {
        std::mt19937_64 rng(initial_seed);
        const auto hc_params = runners::HillClimbingParameters{.max_idle_iterations = 10000000UL, .max_evaluations = 10000000UL};
        auto hc_hard = el::make_runner<runners::HillClimbing>(hc_params)
            | (el::solution_manager<TT_SolutionManager>() | el::component<Conflicts>())
            | move_or_swap_hard(o.swap_rate);
        auto hc_full = el::make_runner<runners::HillClimbing>(hc_params)
            | (el::solution_manager<TT_SolutionManager>() | el::cost::hard_soft(el::component<Conflicts>(), soft_cost()))
            | move_or_swap(o.swap_rate);
        auto sa = el::make_runner<runners::SimulatedAnnealing<runners::temperature::Hybrid>>(
                      runners::SimulatedAnnealingParameters<runners::temperature::HybridParameters>{
                          .temperature = {.initial_temperature = o.start_temperature,
                                          .final_temperature = o.min_temperature,
                                          .cooling_rate = o.cooling_rate,
                                          .allowed_iterations = o.max_evaluations,
                                          .accepted_ratio = o.neighbors_accepted_ratio}})
            | (el::solution_manager<TT_SolutionManager>() | soft_cost())
            | kick(o.biases);
        return solve(in, rng, hc_hard, hc_full, sa, el::stop_at(0), el::stop_at(0));
      }
    }();

    const TT_State& out = outcome.solution;
    const int cc1 = Conflicts(in).evaluate(out), cc3 = RoomCapacity(in).evaluate(out), cc4 = MinWorkingDays(in).evaluate(out),
              cc5 = IsolatedLectures(in).evaluate(out), cc6 = RoomStability(in).evaluate(out);
    const int total = cc3 + static_cast<int>(Faculty::MIN_WORKING_DAYS_COST) * cc4 + static_cast<int>(Faculty::ISOLATED_LECTURES_COST) * cc5
        + static_cast<int>(Faculty::STABILITY_COST) * cc6;
    if (o.check)
    {
      std::string why;
      if (!out.CheckRedundantData(&why))
        throw runtime_error("final solution not consistent: " + why);
    }
    if (o.irace)
      cout << total << endl;
    else if (!o.output_file.empty())
    { // writes the output in the file and one line of summary in cout (to be captured for a log file)
      ofstream os(o.output_file);
      os << out << endl;
      os << "Cost: " << total << endl;
      os << "Time: " << outcome.time_sa << endl;
      os.close();
      string point = o.output_file;
      point = point.substr(point.find_last_of("_") + 1);
      point = point.substr(0, point.find_last_of("."));
      cout << instance_name << "; " << point << "; " << o.method
           << "; " << outcome.violations_s1 << "; " << cc1 << "; " << total << "; " << outcome.time_s1 << "; " << outcome.time_sa << "; " << initial_seed << "; " << outcome.sa_iterations;
      // as EL3 CostComponent::Cost: the weighted value of each component
      for (int v : {cc1, cc3, static_cast<int>(Faculty::MIN_WORKING_DAYS_COST) * cc4,
                    static_cast<int>(Faculty::ISOLATED_LECTURES_COST) * cc5, static_cast<int>(Faculty::STABILITY_COST) * cc6})
        cout << "; " << v;
      cout << "; " << outcome.evaluations << endl; // EL4 port: total evaluations (all stages)
    }
    else
    { // NOTE: time of initial solution procedure not included
      cout << out << endl;
      cout << "Cost: " << total << endl;
      cout << "Violations: " << cc1 << endl;
      cout << "Time: " << outcome.time_sa << endl;
    }
    return 0;
  }
  catch (const std::exception& e)
  {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }
}
