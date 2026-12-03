// File ctt_helpers.hpp -- EasyLocal 4 port of CTT_Helpers.hh/.cc
// (iolab-uniud/cb-ctt), part 1: solution manager, cost components, and the
// MoveLecture and SwapLectures neighborhoods of the initial-solution procedure.
//
// The bodies of the methods are those of the original, with the EasyLocal++ 3
// names mapped to EasyLocal 4 ones (FirstMove -> first_move, ...). The input
// is reached through `in`, a local alias of input(), so that the bodies stay
// textually close to the original. Random numbers are drawn with
// ctt::rnd::uniform (see ctt_random.hpp) instead of Random::Uniform.
#ifndef CTT_HELPERS_HPP
#define CTT_HELPERS_HPP

#include "ctt_data.hpp"
#include "ctt_random.hpp"

#include <easylocal/helpers/neighborhood_explorer.hpp>
#include <easylocal/helpers/solution_manager.hpp>
#include <easylocal/utils/input_base.hpp>

#include <istream>
#include <optional>
#include <ostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ctt
{

// ---------------------------------------------------------------------------
// Input and solution I/O hooks (found by EasyLocal 4 through ADL)
// ---------------------------------------------------------------------------

// The solution format of ITC 2007: one line "course room day period" per lecture.
inline TT_State read_solution(const Faculty& in, std::istream& is)
{
  TT_State st(in);
  string course_name, room_name;
  unsigned day, period;
  st.ResetState();
  while (is >> course_name >> room_name >> day >> period)
  {
    int c = in.CourseIndex(course_name), r = in.RoomIndex(room_name);
    if (c < 0 || r < 0 || day >= in.Days() || period >= in.PeriodsPerDay())
      throw invalid_argument("Solution inconsistent with instance");
    st(c, day * in.PeriodsPerDay() + period) = r;
  }
  st.UpdateRedundantStateData();
  return st;
}

inline void write_solution(const Faculty&, const TT_State& st, std::ostream& os)
{
  os << st;
}

// ---------------------------------------------------------------------------
// Solution manager
// ---------------------------------------------------------------------------

class TT_SolutionManager : public easylocal::solution_manager_base<Faculty, TT_State>
{
public:
  using solution_manager_base::solution_manager_base;

  // EL3: RandomState
  template<std::uniform_random_bit_generator RNG>
  TT_State random_solution(RNG& rng) const
  {
    TT_State st(input());
    while (!TryRandomState(st, rng))
      ;
    st.UpdateRedundantStateData();
    return st;
  }

  // EL3 CheckConsistency checked conflicts (a cost component, here): in EL4 the
  // validity is the well-formedness of the representation, which also checks
  // that the redundant data agree with the timetable.
  bool is_valid(const TT_State& st) const
  {
    // (the solution keeps a pointer to its Faculty: it must describe the same
    // instance, possibly another copy of it, as in the testing fixtures)
    return st.Input().Name() == input().Name() && st.Input().Courses() == input().Courses()
      && st.Input().Rooms() == input().Rooms() && st.Input().Periods() == input().Periods()
      && st.CheckRedundantData();
  }

protected:
  template<class RNG>
  bool TryRandomState(TT_State& st, RNG& rng) const
  {
    const Faculty& in = input();
    unsigned c, p, r, j, i;
    unsigned tries;
    const unsigned MAX_TRIES = 100;
    st.ResetState();

    for (c = 0; c < in.Courses(); c++)
    {
      unsigned lectures = in.CourseVector(c).Lectures();
      for (j = 0; j < lectures; j++)
      {
        tries = 0;
        do // cycle until the period is free and available
        {
          i = rnd::uniform<unsigned>(rng, 0, in.AvailablePeriods(c) - 1);
          p = in.AvailablePeriod(c, i);
          r = rnd::uniform<unsigned>(rng, 0, in.Rooms() - 1);
          tries++;
        } while ((st(c, p) != -1 || st.RoomLecture(r, p) != -1) && tries < MAX_TRIES);
        if ((st(c, p) != -1 || st.RoomLecture(r, p) != -1))
          return false;
        st(c, p) = r;
        st.SetRoomLecture(r, p, c);
      }
    }
    return true;
  }
};

// ---------------------------------------------------------------------------
// Cost components (EL3: CostComponent::ComputeCost -> evaluate)
// Weights and hard/soft roles are in the cost expressions (ctt_main.cpp).
// ---------------------------------------------------------------------------

class Conflicts : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  static std::string_view name() { return "CourseConflicts"; }
  int evaluate(const TT_State& st) const
  {
    const Faculty& in = input();
    unsigned c1, c2, p, i, cost = 0;
    for (c1 = 0; c1 < in.Courses(); c1++)
      for (i = 0; i < in.CourseConflicts(c1); i++)
      {
        c2 = in.CourseConflict(c1, i);
        if (c2 > c1) // don't count twice
          for (p = 0; p < in.Periods(); p++)
            if (st(c1, p) != -1 && st(c2, p) != -1)
              cost++;
      }
    return cost;
  }
};

class RoomCapacity : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  static std::string_view name() { return "RoomCapacity"; }
  int evaluate(const TT_State& st) const
  {
    const Faculty& in = input();
    unsigned c, p, i, cost = 0;
    int r;
    for (c = 0; c < in.Courses(); c++)
      for (i = 0; i < in.CourseVector(c).Lectures(); i++)
      {
        p = st.LecturePeriod(c, i);
        r = st(c, p);
        if (in.RoomVector(r).Capacity() < in.CourseVector(c).Students())
          cost += in.CourseVector(c).Students() - in.RoomVector(r).Capacity();
      }
    return cost;
  }
};

class MinWorkingDays : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  static std::string_view name() { return "MinWorkingDays"; }
  int evaluate(const TT_State& st) const
  {
    const Faculty& in = input();
    unsigned c, cost = 0;
    for (c = 0; c < in.Courses(); c++)
      if (st.WorkingDays(c) < in.CourseVector(c).MinWorkingDays())
        cost += in.CourseVector(c).MinWorkingDays() - st.WorkingDays(c);
    return cost;
  }
};

class IsolatedLectures : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  static std::string_view name() { return "IsolatedLectures"; }
  int evaluate(const TT_State& st) const
  {
    const Faculty& in = input();
    unsigned g, p, cost = 0, ppd = in.PeriodsPerDay();

    for (g = 0; g < in.Curricula(); g++)
    {
      for (p = 0; p < in.Periods(); p++)
        if (st.CurriculumPeriodLectures(g, p) > 0)
        {
          if (p % ppd == 0)
          {
            if (st.CurriculumPeriodLectures(g, p + 1) == 0)
              cost += st.CurriculumPeriodLectures(g, p);
          }
          else if (p % ppd == ppd - 1)
          {
            if (st.CurriculumPeriodLectures(g, p - 1) == 0)
              cost += st.CurriculumPeriodLectures(g, p);
          }
          else
          {
            if (st.CurriculumPeriodLectures(g, p + 1) == 0 && st.CurriculumPeriodLectures(g, p - 1) == 0)
              cost += st.CurriculumPeriodLectures(g, p);
          }
        }
    }
    return cost;
  }
};

class RoomStability : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  static std::string_view name() { return "RoomStability"; }
  int evaluate(const TT_State& st) const
  {
    const Faculty& in = input();
    unsigned c, l, l1, cost = 0, rooms;

    for (c = 0; c < in.Courses(); c++)
    {
      rooms = 0; // number of rooms used by course c
      for (l = 0; l < in.CourseVector(c).Lectures(); l++)
      {
        for (l1 = 0; l1 < l; l1++)
          if (st.LectureRoom(c, l1) == st.LectureRoom(c, l))
            break;
        if (l1 == l)
          rooms++;
      }
      cost += rooms - 1;
    }
    return cost;
  }
};

// ---------------------------------------------------------------------------
// MoveLecture neighborhood (initial solution procedure)
// ---------------------------------------------------------------------------

struct MoveLecture
{
  unsigned course = 0, from = 0, from_index = 0, to = 0, old_room = 0, new_room = 0;
  // enumerated attributes: course, from_index, to, new_room (as EL3 operator==)
  friend bool operator==(const MoveLecture& m1, const MoveLecture& m2)
  {
    return m1.course == m2.course && m1.from_index == m2.from_index && m1.to == m2.to && m1.new_room == m2.new_room;
  }
  friend ostream& operator<<(ostream& os, const MoveLecture& mv)
  {
    return os << mv.course << ':' << mv.from << "->" << mv.to << "|" << mv.old_room << "-" << mv.new_room;
  }
};

class TT_MoveLectureNeighborhoodExplorer
    : public easylocal::neighborhood_explorer_base<TT_SolutionManager, MoveLecture>
{
public:
  using neighborhood_explorer_base::neighborhood_explorer_base;
  static std::string_view name() { return "MoveLecture"; }

  template<std::uniform_random_bit_generator RNG>
  std::optional<MoveLecture> random_move(const TT_State& st, RNG& rng) const
  {
    const Faculty& in = input();
    MoveLecture mv;
    unsigned lecture, i;
    do
    { // NOTE: with RoomOccupation removed, the first random must be in the loop (it was outside before), for the risk of infinite loop
      lecture = rnd::uniform<unsigned>(rng, 0, in.TotalLectures() - 1);
      mv.course = in.LectureCourse(lecture);
      mv.from_index = in.LecturePosition(lecture);
      mv.from = st.LecturePeriod(mv.course, mv.from_index);

      mv.old_room = st(mv.course, mv.from);
      i = rnd::uniform<unsigned>(rng, 0, in.AvailablePeriods(mv.course) - 1);
      mv.to = in.AvailablePeriod(mv.course, i);
      if (mv.to == mv.from)
      {
        mv.new_room = rnd::uniform<unsigned>(rng, 0, in.Rooms() - 2);
        if (mv.new_room >= mv.old_room)
          mv.new_room++;
      }
      else
        mv.new_room = rnd::uniform<unsigned>(rng, 0, in.Rooms() - 1);
    } while ((st(mv.course, mv.to) != -1 && mv.to != mv.from) || st.RoomLecture(mv.new_room, mv.to) != -1
             || !in.Available(mv.course, mv.to));
    return mv;
  }

  bool is_valid(const TT_State& st, const MoveLecture& mv) const
  {
    const Faculty& in = input();
    return mv.course < in.Courses() && mv.from_index < in.CourseVector(mv.course).Lectures()
      && mv.from == st.LecturePeriod(mv.course, mv.from_index) && mv.old_room == static_cast<unsigned>(st(mv.course, mv.from))
      && mv.to < in.Periods() && mv.new_room < in.Rooms()
      && FeasibleMove(st, mv);
  }

  void make_move(TT_State& st, const MoveLecture& mv) const
  {
    st.MoveLecture(mv.course, mv.from_index, mv.from, mv.to, mv.old_room, mv.new_room);
  }

  // EL3 FirstMove does not check feasibility; EL4 enumerates valid moves only.
  bool first_move(const TT_State& st, MoveLecture& mv) const
  {
    const Faculty& in = input();
    mv.course = 0;
    while (in.CourseVector(mv.course).Lectures() == 0) // EL4 port: skip courses without lectures (F5)
      if (++mv.course == in.Courses())
        return false;
    FirstFromPeriod(st, mv);
    mv.old_room = st(mv.course, mv.from);
    FirstToPeriod(st, mv);
    FirstNewRoom(st, mv);
    return FeasibleMove(st, mv) || next_move(st, mv);
  }

  bool next_move(const TT_State& st, MoveLecture& mv) const
  {
    do
      if (!AnyNextMove(st, mv))
        return false;
    while (!FeasibleMove(st, mv));
    return true;
  }

protected:
  bool FeasibleMove(const TT_State& st, const MoveLecture& mv) const
  {
    const Faculty& in = input();
    return (st(mv.course, mv.to) == -1 || mv.to == mv.from)
      && st.RoomLecture(mv.new_room, mv.to) == -1
      && in.Available(mv.course, mv.to)
      && (mv.new_room != mv.old_room || mv.to != mv.from);
  }

  bool AnyNextMove(const TT_State& st, MoveLecture& mv) const
  {
    const Faculty& in = input();
    if (NextNewRoom(st, mv))
      return true;
    else if (NextToPeriod(st, mv))
    {
      FirstNewRoom(st, mv);
      return true;
    }
    else if (NextFromPeriod(st, mv))
    {
      mv.old_room = st(mv.course, mv.from);
      FirstToPeriod(st, mv);
      FirstNewRoom(st, mv);
      return true;
    }
    else if (mv.course < in.Courses() - 1)
    {
      do // EL4 port: skip courses without lectures (F5)
        if (++mv.course == in.Courses())
          return false;
      while (in.CourseVector(mv.course).Lectures() == 0);
      FirstFromPeriod(st, mv);
      mv.old_room = st(mv.course, mv.from);
      FirstToPeriod(st, mv);
      FirstNewRoom(st, mv);
      return true;
    }
    else
      return false;
  }

  void FirstNewRoom(const TT_State&, MoveLecture& mv) const
  {
    if (mv.from != mv.to)
      mv.new_room = 0;
    else if (mv.old_room == 0)
      mv.new_room = 1;
    else
      mv.new_room = 0;
  }

  void FirstToPeriod(const TT_State& st, MoveLecture& mv) const
  {
    const Faculty& in = input();
    mv.to = 0;
    while ((st(mv.course, mv.to) != -1 && mv.to != mv.from) || !in.Available(mv.course, mv.to))
      mv.to++;
  }

  void FirstFromPeriod(const TT_State& st, MoveLecture& mv) const
  {
    mv.from_index = 0;
    mv.from = st.LecturePeriod(mv.course, mv.from_index);
  }

  bool NextNewRoom(const TT_State&, MoveLecture& mv) const
  {
    const Faculty& in = input();
    mv.new_room++;
    if (mv.new_room == mv.old_room && mv.from == mv.to) // skip null moves
      mv.new_room++;
    return mv.new_room < in.Rooms();
  }

  bool NextToPeriod(const TT_State& st, MoveLecture& mv) const
  {
    const Faculty& in = input();
    do
    {
      mv.to++;
      if (mv.to == in.Periods())
        return false;
    } while ((st(mv.course, mv.to) != -1 && mv.to != mv.from) || !in.Available(mv.course, mv.to));
    return true;
  }

  bool NextFromPeriod(const TT_State& st, MoveLecture& mv) const
  {
    const Faculty& in = input();
    mv.from_index++;
    if (mv.from_index == in.CourseVector(mv.course).Lectures())
      return false;
    else
    {
      mv.from = st.LecturePeriod(mv.course, mv.from_index);
      return true;
    }
  }
};

class MoveLectureDeltaConflicts : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const MoveLecture& mv) const
  {
    return st.CoursePeriodConflicts(mv.course, mv.to) - st.CoursePeriodConflicts(mv.course, mv.from);
  }
};

class MoveLectureDeltaRoomCapacity : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State&, const MoveLecture& mv) const
  {
    const Faculty& in = input();
    int cost = 0;
    if (in.RoomVector(mv.old_room).Capacity() < in.CourseVector(mv.course).Students())
      cost -= in.CourseVector(mv.course).Students() - in.RoomVector(mv.old_room).Capacity();
    if (in.RoomVector(mv.new_room).Capacity() < in.CourseVector(mv.course).Students())
      cost += in.CourseVector(mv.course).Students() - in.RoomVector(mv.new_room).Capacity();
    return cost;
  }
};

class MoveLectureDeltaMinWorkingDays : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const MoveLecture& mv) const
  {
    const Faculty& in = input();
    unsigned from_day = mv.from / in.PeriodsPerDay();
    unsigned to_day = mv.to / in.PeriodsPerDay();

    if (from_day == to_day)
      return 0;
    if (st.WorkingDays(mv.course) <= in.CourseVector(mv.course).MinWorkingDays()
        && st.CourseDailyLectures(mv.course, from_day) == 1
        && st.CourseDailyLectures(mv.course, to_day) >= 1)
      return 1;
    if (st.WorkingDays(mv.course) < in.CourseVector(mv.course).MinWorkingDays()
        && st.CourseDailyLectures(mv.course, from_day) > 1
        && st.CourseDailyLectures(mv.course, to_day) == 0)
      return -1;
    return 0;
  }
};

class MoveLectureDeltaIsolatedLectures : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const MoveLecture& mv) const
  {
    // simulate partially the move, compute the cost, and undo the simulation
    // (it is complex to do it without the simulation)
    const Faculty& in = input();
    TT_State& st1 = const_cast<TT_State&>(st); // force constness of st

    unsigned a, g;
    int cost = 0;

    if (mv.from == mv.to)
      return 0;
    for (a = 0; a < in.CourseCurricula(mv.course); a++)
    {
      g = in.CourseCurriculum(mv.course, a);
      cost += st.IsolatedLecturesRemoveCost(g, mv.from);
      // simulate the removal from mv.from (then undo it),
      // because it might interfere with the add cost in mv.to
      st1.DecCurriculumPeriodLectures(g, mv.from);
      cost += st.IsolatedLecturesAddCost(g, mv.to);
      // undo the removal
      st1.IncCurriculumPeriodLectures(g, mv.from);
    }
    return cost;
  }
};

class MoveLectureDeltaRoomStability : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const MoveLecture& mv) const
  {
    int cost = 0;

    if (mv.old_room == mv.new_room)
      return 0;
    if (st.CourseRoom(mv.course, mv.old_room) == 1)
      cost--;
    if (st.CourseRoom(mv.course, mv.new_room) == 0)
      cost++;
    return cost;
  }
};

// ---------------------------------------------------------------------------
// SwapLectures neighborhood (initial solution procedure)
// ---------------------------------------------------------------------------

struct SwapLectures
{
  unsigned course1 = 0, period1 = 0, lecture_index1 = 0, room1 = 0;
  unsigned course2 = 0, period2 = 0, lecture_index2 = 0, room2 = 0;
  friend bool operator==(const SwapLectures&, const SwapLectures&) = default;
  friend ostream& operator<<(ostream& os, const SwapLectures& mv)
  {
    return os << mv.course1 << ':' << mv.period1 << '|' << mv.room1 << "<->"
              << mv.course2 << ':' << mv.period2 << '|' << mv.room2;
  }
};

class TT_SwapLecturesNeighborhoodExplorer
    : public easylocal::neighborhood_explorer_base<TT_SolutionManager, SwapLectures>
{
public:
  using neighborhood_explorer_base::neighborhood_explorer_base;
  static std::string_view name() { return "SwapLectures"; }

  template<std::uniform_random_bit_generator RNG>
  std::optional<SwapLectures> random_move(const TT_State& st, RNG& rng) const
  {
    const Faculty& in = input();
    SwapLectures mv;
    unsigned lecture1, lecture2;
    do
    {
      lecture1 = rnd::uniform<unsigned>(rng, 0, in.TotalLectures() - 1);
      lecture2 = rnd::uniform<unsigned>(rng, 0, in.TotalLectures() - 1);
      mv.course1 = in.LectureCourse(lecture1);
      mv.lecture_index1 = in.LecturePosition(lecture1);
      mv.course2 = in.LectureCourse(lecture2);
      mv.lecture_index2 = in.LecturePosition(lecture2);
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
      mv.period2 = st.LecturePeriod(mv.course2, mv.lecture_index2);
    } while (mv.course1 == mv.course2 || !in.Available(mv.course1, mv.period2) || !in.Available(mv.course2, mv.period1)
             || st(mv.course1, mv.period2) != -1 || st(mv.course2, mv.period1) != -1);

    if (mv.course1 > mv.course2)
    {
      swap(mv.course1, mv.course2);
      swap(mv.period1, mv.period2);
      swap(mv.lecture_index1, mv.lecture_index2);
    }
    mv.room1 = st(mv.course1, mv.period1);
    mv.room2 = st(mv.course2, mv.period2);
    return mv;
  }

  bool is_valid(const TT_State& st, const SwapLectures& mv) const
  {
    const Faculty& in = input();
    return mv.course1 < in.Courses() && mv.course2 < in.Courses() && mv.course1 != mv.course2
      && mv.lecture_index1 < in.CourseVector(mv.course1).Lectures() && mv.lecture_index2 < in.CourseVector(mv.course2).Lectures()
      && mv.period1 == st.LecturePeriod(mv.course1, mv.lecture_index1) && mv.period2 == st.LecturePeriod(mv.course2, mv.lecture_index2)
      && mv.room1 == static_cast<unsigned>(st(mv.course1, mv.period1)) && mv.room2 == static_cast<unsigned>(st(mv.course2, mv.period2))
      && FeasibleMove(st, mv);
  }

  void make_move(TT_State& st, const SwapLectures& mv) const
  {
    st.SwapLectures(mv.course1, mv.lecture_index1, mv.period1, mv.room1,
                    mv.course2, mv.lecture_index2, mv.period2, mv.room2);
  }

  bool first_move(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    mv.course1 = 0;
    while (mv.course1 < in.Courses() - 1 && !FirstPeriod1(st, mv)) // EL4: bounded (EL3 assumed a swap exists)
      mv.course1++;
    return mv.course1 < in.Courses() - 1;
  }

  bool next_move(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    if (NextPeriod2(st, mv))
      return true;
    else if (NextCourse2(st, mv))
      return true;
    else if (NextPeriod1(st, mv))
      return true;
    else
    {
      do
        mv.course1++;
      while (mv.course1 < in.Courses() - 1 && !FirstPeriod1(st, mv)); // skip the last course
      return mv.course1 < in.Courses() - 1;
    }
  }

protected:
  bool FeasibleMove(const TT_State& st, const SwapLectures& mv) const
  {
    const Faculty& in = input();
    return in.Available(mv.course1, mv.period2)
      && in.Available(mv.course2, mv.period1)
      && st(mv.course1, mv.period2) == -1
      && st(mv.course2, mv.period1) == -1;
  }

  bool FirstPeriod2(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    if (in.CourseVector(mv.course2).Lectures() == 0) // EL4 port: course without lectures (F5)
      return false;
    mv.lecture_index2 = 0;
    mv.period2 = st.LecturePeriod(mv.course2, mv.lecture_index2);

    while (st(mv.course1, mv.period2) != -1 || !in.Available(mv.course1, mv.period2))
    {
      mv.lecture_index2++;
      if (mv.lecture_index2 == in.CourseVector(mv.course2).Lectures())
        return false;
      mv.period2 = st.LecturePeriod(mv.course2, mv.lecture_index2);
    }
    mv.room2 = st(mv.course2, mv.period2);
    return true;
  }

  bool NextPeriod2(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    do
    {
      mv.lecture_index2++;
      if (mv.lecture_index2 == in.CourseVector(mv.course2).Lectures())
        return false;
      else
        mv.period2 = st.LecturePeriod(mv.course2, mv.lecture_index2);
    } while (st(mv.course1, mv.period2) != -1 || !in.Available(mv.course1, mv.period2));
    mv.room2 = st(mv.course2, mv.period2);
    return true;
  }

  bool FirstCourse2(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    mv.course2 = mv.course1 + 1;
    if (mv.course2 == in.Courses()) // EL4: bounded
      return false;
    while (st(mv.course2, mv.period1) != -1 || !in.Available(mv.course2, mv.period1) || !FirstPeriod2(st, mv))
    {
      mv.course2++;
      if (mv.course2 == in.Courses())
        return false;
    }
    return true;
  }

  bool NextCourse2(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    do
    {
      mv.course2++;
      if (mv.course2 == in.Courses())
        return false;
    } while (mv.course2 == mv.course1 || st(mv.course2, mv.period1) != -1
             || !in.Available(mv.course2, mv.period1) || !FirstPeriod2(st, mv));
    return true;
  }

  bool FirstPeriod1(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    if (input().CourseVector(mv.course1).Lectures() == 0) // EL4 port: course without lectures (F5)
      return false;
    mv.lecture_index1 = 0;
    mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
    mv.room1 = st(mv.course1, mv.period1);
    while (!FirstCourse2(st, mv))
    {
      mv.lecture_index1++;
      if (mv.lecture_index1 == in.CourseVector(mv.course1).Lectures())
        return false;
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
      mv.room1 = st(mv.course1, mv.period1);
    }
    return true;
  }

  bool NextPeriod1(const TT_State& st, SwapLectures& mv) const
  {
    const Faculty& in = input();
    do
    {
      mv.lecture_index1++;
      if (mv.lecture_index1 == in.CourseVector(mv.course1).Lectures())
        return false;
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
      mv.room1 = st(mv.course1, mv.period1);
    } while (!FirstCourse2(st, mv));
    return true;
  }
};

class SwapLecturesDeltaConflicts : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const SwapLectures& mv) const
  {
    const Faculty& in = input();
    int cost = 0;

    cost -= st.CoursePeriodConflicts(mv.course1, mv.period1);
    cost += st.CoursePeriodConflicts(mv.course1, mv.period2);
    cost -= st.CoursePeriodConflicts(mv.course2, mv.period2);
    cost += st.CoursePeriodConflicts(mv.course2, mv.period1);

    if (in.Conflict(mv.course1, mv.course2))
      cost -= 2; // remove two "apparent" conflicts added above
    return cost;
  }
};

class SwapLecturesDeltaRoomCapacity : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State&, const SwapLectures& mv) const
  {
    const Faculty& in = input();
    int cost = 0;
    if (in.RoomVector(mv.room1).Capacity() < in.CourseVector(mv.course1).Students())
      cost -= in.CourseVector(mv.course1).Students() - in.RoomVector(mv.room1).Capacity();
    if (in.RoomVector(mv.room2).Capacity() < in.CourseVector(mv.course1).Students())
      cost += in.CourseVector(mv.course1).Students() - in.RoomVector(mv.room2).Capacity();
    if (in.RoomVector(mv.room2).Capacity() < in.CourseVector(mv.course2).Students())
      cost -= in.CourseVector(mv.course2).Students() - in.RoomVector(mv.room2).Capacity();
    if (in.RoomVector(mv.room1).Capacity() < in.CourseVector(mv.course2).Students())
      cost += in.CourseVector(mv.course2).Students() - in.RoomVector(mv.room1).Capacity();
    return cost;
  }
};

class SwapLecturesDeltaMinWorkingDays : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const SwapLectures& mv) const
  {
    const Faculty& in = input();
    int cost = 0;
    unsigned day1 = mv.period1 / in.PeriodsPerDay();
    unsigned day2 = mv.period2 / in.PeriodsPerDay();

    if (day1 == day2)
      return 0;
    if (st.WorkingDays(mv.course1) <= in.CourseVector(mv.course1).MinWorkingDays()
        && st.CourseDailyLectures(mv.course1, day1) == 1
        && st.CourseDailyLectures(mv.course1, day2) >= 1)
      cost++;
    else if (st.WorkingDays(mv.course1) < in.CourseVector(mv.course1).MinWorkingDays()
             && st.CourseDailyLectures(mv.course1, day1) > 1
             && st.CourseDailyLectures(mv.course1, day2) == 0)
      cost--;
    if (st.WorkingDays(mv.course2) <= in.CourseVector(mv.course2).MinWorkingDays()
        && st.CourseDailyLectures(mv.course2, day2) == 1
        && st.CourseDailyLectures(mv.course2, day1) >= 1)
      cost++;
    else if (st.WorkingDays(mv.course2) < in.CourseVector(mv.course2).MinWorkingDays()
             && st.CourseDailyLectures(mv.course2, day2) > 1
             && st.CourseDailyLectures(mv.course2, day1) == 0)
      cost--;
    return cost;
  }
};

class SwapLecturesDeltaIsolatedLectures : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const SwapLectures& mv) const
  {
    const Faculty& in = input();
    TT_State& st1 = const_cast<TT_State&>(st); // force constness of st
    unsigned a, g;
    int cost = 0;

    if (mv.period1 == mv.period2)
      return 0;

    for (a = 0; a < in.CourseCurricula(mv.course1); a++)
    {
      g = in.CourseCurriculum(mv.course1, a);
      if (in.CurriculumMember(mv.course2, g))
        continue;
      cost += st.IsolatedLecturesRemoveCost(g, mv.period1);
      st1.DecCurriculumPeriodLectures(g, mv.period1);
      cost += st.IsolatedLecturesAddCost(g, mv.period2);
      st1.IncCurriculumPeriodLectures(g, mv.period1);
    }
    for (a = 0; a < in.CourseCurricula(mv.course2); a++)
    {
      g = in.CourseCurriculum(mv.course2, a);
      if (in.CurriculumMember(mv.course1, g))
        continue;
      cost += st.IsolatedLecturesRemoveCost(g, mv.period2);
      st1.DecCurriculumPeriodLectures(g, mv.period2);
      cost += st.IsolatedLecturesAddCost(g, mv.period1);
      st1.IncCurriculumPeriodLectures(g, mv.period2);
    }
    return cost;
  }
};

class SwapLecturesDeltaRoomStability : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const SwapLectures& mv) const
  {
    int cost = 0;

    if (mv.room1 == mv.room2)
      return 0;
    if (st.CourseRoom(mv.course1, mv.room1) == 1)
      cost--;
    if (st.CourseRoom(mv.course1, mv.room2) == 0)
      cost++;
    if (st.CourseRoom(mv.course2, mv.room2) == 1)
      cost--;
    if (st.CourseRoom(mv.course2, mv.room1) == 0)
      cost++;
    return cost;
  }
};

} // namespace ctt

#endif
