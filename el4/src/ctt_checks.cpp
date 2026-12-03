// File ctt_checks.cpp -- correctness checks of the EasyLocal 4 port (audit).
//
// Usage: ctt_el4_checks <instance.ectt> <solution>... [--samples N]
//
// Each solution must be a feasible (conflict-free) timetable of the instance,
// e.g. one written by the original program or by the port (--main::output_file).
// For each one:
//  1. the EasyLocal 4 contract checks (easylocal::testing): solution manager,
//     cost components, the three neighborhoods (enumerated and random moves are
//     valid and keep the solution valid, random moves are enumerated ones), and
//     every delta against the full evaluation on enumerated and random moves;
//  2. a larger randomized test of the Kick neighborhood, the one of the main
//     search: N random moves (default 100000) drawn exactly as the search draws
//     them; for each one, every delta must equal the full re-evaluation of its
//     component after the move, the move must never create a conflict, and the
//     redundant data of the solution must agree with a recomputation; half of
//     the moves are applied, so that the walk visits other solutions.
#include "ctt_helpers.hpp"
#include "ctt_kick.hpp"

#include <easylocal/testing.hpp>

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace elt = easylocal::testing;
using namespace ctt;

namespace
{

Faculty load_faculty(const std::string& path)
{
  std::ifstream is(path);
  if (!is)
    throw std::runtime_error("cannot open " + path);
  return Faculty::read(is);
}

TT_State load_solution(const Faculty& in, const std::string& path)
{
  std::ifstream is(path);
  if (!is)
    throw std::runtime_error("cannot open " + path);
  // the files written with --main::output_file end with "Cost:"/"Time:" lines
  std::string line, body;
  while (std::getline(is, line))
    if (line.rfind("Cost:", 0) != 0 && line.rfind("Time:", 0) != 0)
      body += line + '\n';
  std::istringstream ss(body);
  return read_solution(in, ss);
}

template<class Delta, class Component>
bool check_one(const char* name, const Faculty& in, TT_State& st, const Kick& mv, const TT_KickNeighborhoodExplorer& nhe)
{
  const Component component(in);
  const Delta delta(in);
  const int before = component.evaluate(st);
  const int d = delta.delta_evaluate(st, mv);
  TT_State after = st;
  nhe.make_move(after, mv);
  const int full = component.evaluate(after);
  if (before + d != full)
  {
    std::cerr << "  MISMATCH " << name << " move " << mv << ": " << before << " + " << d << " != " << full << '\n';
    return false;
  }
  return true;
}

std::size_t kick_random_test(const Faculty& in, const TT_State& start, std::size_t samples, unsigned seed)
{
  TT_SolutionManager sm(in);
  TT_KickNeighborhoodExplorer nhe(sm, KickBiases{});
  El3CompatRng rng(seed);
  TT_State st = start;
  std::size_t failures = 0, applied = 0, swaps = 0, two_legs = 0;
  for (std::size_t i = 0; i < samples && failures < 10; ++i)
  {
    const Kick mv = *nhe.random_move(st, rng);
    if (mv.course2 != -1)
    {
      ++two_legs;
      if (mv.period3 == mv.period1 && mv.room3 == mv.room1)
        ++swaps;
    }
    bool ok = nhe.is_valid(st, mv);
    if (!ok)
      std::cerr << "  INVALID random move " << mv << '\n';
    ok &= check_one<KickDeltaRoomCapacity, RoomCapacity>("RoomCapacity", in, st, mv, nhe);
    ok &= check_one<KickDeltaMinWorkingDays, MinWorkingDays>("MinWorkingDays", in, st, mv, nhe);
    ok &= check_one<KickDeltaIsolatedLectures, IsolatedLectures>("IsolatedLectures", in, st, mv, nhe);
    ok &= check_one<KickDeltaRoomStability, RoomStability>("RoomStability", in, st, mv, nhe);
    TT_State after = st;
    nhe.make_move(after, mv);
    if (Conflicts(in).evaluate(after) != 0)
    {
      std::cerr << "  CONFLICT created by " << mv << '\n';
      ok = false;
    }
    std::string why;
    if (!after.CheckRedundantData(&why))
    {
      std::cerr << "  INCONSISTENT redundant data after " << mv << ": " << why << '\n';
      ok = false;
    }
    if (!ok)
      ++failures;
    if (i % 2 == 0)
    {
      st = std::move(after);
      ++applied;
    }
  }
  std::cout << "  kick random test: " << samples << " moves (" << two_legs << " with two legs, " << swaps
            << " swaps), " << applied << " applied, " << failures << " failures\n";
  return failures;
}

} // namespace

int main(int argc, char* argv[])
{
  if (argc < 3)
  {
    std::cerr << "usage: " << argv[0] << " <instance.ectt> <solution>... [--samples N] [--kick-enumeration-limit N]\n";
    return 2;
  }
  std::size_t samples = 100000;
  // the Kick neighborhood check enumerates every Kick (about the square of
  // lectures x periods x rooms): on the largest instances it does not fit in
  // memory or time, so above this size it is skipped (the delta checks of the
  // Kick and the random Kick test still run)
  std::size_t kick_enumeration_limit = 3000000;
  std::vector<std::string> solutions;
  for (int i = 2; i < argc; ++i)
  {
    std::string a = argv[i];
    if (a == "--samples" && i + 1 < argc)
      samples = std::stoul(argv[++i]);
    else if (a == "--kick-enumeration-limit" && i + 1 < argc)
      kick_enumeration_limit = std::stoul(argv[++i]);
    else
      solutions.push_back(a);
  }
  const Faculty in = load_faculty(argv[1]);
  std::size_t failures = 0;
  unsigned seed = 1;
  for (const auto& path : solutions)
  {
    TT_State st = load_solution(in, path);
    std::cout << path << ": conflicts " << Conflicts(in).evaluate(st) << '\n';
    if (Conflicts(in).evaluate(st) != 0)
    {
      std::cerr << "  the solution is not feasible\n";
      ++failures;
      continue;
    }
    { // 1a. MoveLecture and SwapLectures, also from random (infeasible) solutions
      elt::fixture<TT_SolutionManager> f{Faculty(in), st, {.seed = seed}};
      // with every room occupied in every period (instance test4) there is no
      // MoveLecture: its random move would loop forever, and the solver uses
      // swaps only (see ctt_main.cpp)
      const bool ml = in.TotalLectures() != in.Periods() * in.Rooms();
      if (!ml)
        std::cout << "  MoveLecture checks skipped: full occupation, the neighborhood is empty\n";
      const auto r = elt::run_checks(
          elt::check_solution_manager(f),
          elt::check_cost_component<Conflicts>(f),
          elt::check_cost_component<RoomCapacity>(f),
          elt::check_cost_component<MinWorkingDays>(f),
          elt::check_cost_component<IsolatedLectures>(f),
          elt::check_cost_component<RoomStability>(f),
          ml ? elt::check_neighborhood<TT_MoveLectureNeighborhoodExplorer>(f) : elt::check_report{},
          ml ? elt::check_delta_cost_component<TT_MoveLectureNeighborhoodExplorer, Conflicts, MoveLectureDeltaConflicts>(f) : elt::check_report{},
          ml ? elt::check_delta_cost_component<TT_MoveLectureNeighborhoodExplorer, RoomCapacity, MoveLectureDeltaRoomCapacity>(f) : elt::check_report{},
          ml ? elt::check_delta_cost_component<TT_MoveLectureNeighborhoodExplorer, MinWorkingDays, MoveLectureDeltaMinWorkingDays>(f) : elt::check_report{},
          ml ? elt::check_delta_cost_component<TT_MoveLectureNeighborhoodExplorer, IsolatedLectures, MoveLectureDeltaIsolatedLectures>(f) : elt::check_report{},
          ml ? elt::check_delta_cost_component<TT_MoveLectureNeighborhoodExplorer, RoomStability, MoveLectureDeltaRoomStability>(f) : elt::check_report{},
          elt::check_neighborhood<TT_SwapLecturesNeighborhoodExplorer>(f),
          elt::check_delta_cost_component<TT_SwapLecturesNeighborhoodExplorer, Conflicts, SwapLecturesDeltaConflicts>(f),
          elt::check_delta_cost_component<TT_SwapLecturesNeighborhoodExplorer, RoomCapacity, SwapLecturesDeltaRoomCapacity>(f),
          elt::check_delta_cost_component<TT_SwapLecturesNeighborhoodExplorer, MinWorkingDays, SwapLecturesDeltaMinWorkingDays>(f),
          elt::check_delta_cost_component<TT_SwapLecturesNeighborhoodExplorer, IsolatedLectures, SwapLecturesDeltaIsolatedLectures>(f),
          elt::check_delta_cost_component<TT_SwapLecturesNeighborhoodExplorer, RoomStability, SwapLecturesDeltaRoomStability>(f));
      std::cout << "  contract checks (MoveLecture, SwapLectures): " << r << " failed\n";
      failures += r;
    }
    { // 1b. Kick, from the feasible solution only (the Kick assumes no conflicts)
      elt::fixture<TT_SolutionManager> f{Faculty(in), st, {.random_solutions = 0, .seed = seed}};
      const TT_KickNeighborhoodExplorer nhe(f.solution_manager(), KickBiases{});
      const std::size_t size = std::size_t(in.TotalLectures()) * in.Periods() * in.Rooms();
      const bool enumerate = size <= kick_enumeration_limit;
      if (!enumerate)
        std::cout << "  Kick neighborhood check skipped: lectures x periods x rooms = " << size
                  << " > " << kick_enumeration_limit << '\n';
      const auto r = elt::run_checks(
          enumerate ? elt::check_neighborhood(f, nhe) : elt::check_report{},
          elt::check_delta_cost_component(f, nhe, RoomCapacity(f.input()), KickDeltaRoomCapacity(f.input())),
          elt::check_delta_cost_component(f, nhe, MinWorkingDays(f.input()), KickDeltaMinWorkingDays(f.input())),
          elt::check_delta_cost_component(f, nhe, IsolatedLectures(f.input()), KickDeltaIsolatedLectures(f.input())),
          elt::check_delta_cost_component(f, nhe, RoomStability(f.input()), KickDeltaRoomStability(f.input())));
      std::cout << "  contract checks (Kick): " << r << " failed\n";
      failures += r;
    }
    failures += kick_random_test(in, st, samples, seed);
    ++seed;
  }
  std::cout << (failures == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED") << '\n';
  return failures == 0 ? 0 : 1;
}
