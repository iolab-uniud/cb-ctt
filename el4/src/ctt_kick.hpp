// File ctt_kick.hpp -- EasyLocal 4 port of CTT_Helpers.hh/.cc
// (iolab-uniud/cb-ctt), part 2: the Kick neighborhood of the main search
// (Simulated Annealing), in its ENHANCED configuration (the default build of
// the original: -DENHANCED). In that configuration the capacity bias is
// disabled and moves always go to rooms of adequate size, so the
// `capacity_bias` and `adequate_room_bias` options have no effect and the
// corresponding (#ifndef ENHANCED) code is not ported.
#ifndef CTT_KICK_HPP
#define CTT_KICK_HPP

#include "ctt_helpers.hpp"

#include <algorithm>

namespace ctt
{

enum class KickType { MIN_WORKING_DAYS, CRITICAL_COURSE, CAPACITY, STABILITY, UNBIASED };

struct Kick
{ // move lecture 1 to a new pair (period,room)
  // if the room is occupied, move the occupying lecture somewhere else
  // considers the options period1 = period2, period2 = period3, and period1 = period3 (i.e. swap)
  unsigned course1 = 0, period1 = 0, lecture_index1 = 0, room1 = 0;
  int course2 = -1; // -1 if second leg does not exists
  unsigned period2 = 0, lecture_index2 = 0, room2 = 0;
  unsigned period3 = 0, room3 = 0;
  KickType type = KickType::UNBIASED;
  bool swap_move = false;

  // As the EL3 operator== (type and swap_move are not part of the identity).
  friend bool operator==(const Kick& mv1, const Kick& mv2)
  {
    return mv1.course1 == mv2.course1 && mv1.period1 == mv2.period1 && mv1.room1 == mv2.room1
      && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 && mv1.period2 == mv2.period2
      && mv1.room2 == mv2.room2 && mv1.lecture_index2 == mv2.lecture_index2 && mv1.period3 == mv2.period3
      && mv1.room3 == mv2.room3;
  }
  friend ostream& operator<<(ostream& os, const Kick& mv)
  {
    if (mv.course2 != -1)
      return os << mv.course1 << ':' << mv.period1 << '|' << mv.room1 << "->"
                << mv.course2 << ':' << mv.period2 << '|' << mv.room2 << "->"
                << mv.period3 << '|' << mv.room3;
    else
      return os << mv.course1 << ':' << mv.period1 << '|' << mv.room1 << "->"
                << mv.period2 << '|' << mv.room2;
  }
};

// The biases of the Kick neighborhood (EL3: --main::*_bias options).
struct KickBiases
{
  double min_working_days_bias = 0.202; // bias towards moves that target as course1 a course with a violation of min_working_days
  double critical_course_bias = 0.122;  // bias toward course1 being a course inserted in a number of curricula above the threshold
  unsigned critical_course_threshold = 3;
  double stability_bias = 0.146;        // bias towards moves that target as lecture1 a lecture with a violation of stability
  double swap_bias = 0.803;             // bias toward swap moves  period3 = period1 (independently of period1 = period2 or not)
  // NOTE: this is the probability to try a swap, if it is not feasible, it is replaced by a standard Kick
};

class TT_KickNeighborhoodExplorer
    : public easylocal::neighborhood_explorer_base<TT_SolutionManager, Kick>
{
public:
  TT_KickNeighborhoodExplorer(const TT_SolutionManager& sm, const KickBiases& biases)
      : neighborhood_explorer_base(sm),
        min_working_days_bias(biases.min_working_days_bias),
        critical_course_bias(biases.critical_course_bias),
        stability_bias(biases.stability_bias),
        swap_bias(biases.swap_bias)
  {
    // Identify critical courses (if all courses are below threshold, set the threshold to the max)
    // (EL3: in the Faculty constructor)
    const Faculty& in = input();
    unsigned c, l;
    unsigned max_membership_size = 0, threshold_size;
    for (c = 0; c < in.Courses(); c++)
      if (in.CourseCurricula(c) > max_membership_size)
        max_membership_size = in.CourseCurricula(c);
    threshold_size = min(max_membership_size, biases.critical_course_threshold);
    for (c = 0; c < in.Courses(); c++)
      if (in.CourseCurricula(c) >= threshold_size)
        critical_courses.push_back(c);
    for (l = 0; l < in.TotalLectures(); l++)
    {
      c = in.LectureCourse(l);
      if (in.CourseCurricula(c) >= threshold_size)
        critical_lectures.push_back(l);
    }
  }

  static std::string_view name() { return "Kick"; }

  template<std::uniform_random_bit_generator RNG>
  std::optional<Kick> random_move(const TT_State& st, RNG& rng) const
  {
    Kick mv;
    bool found;
    do
    {
      RandomType(st, mv, rng);
      RandomFirstLecture(st, mv, rng);
      found = RandomTargetSlot(st, mv, rng);
      if (found)
      {
        if (mv.course2 != -1)
          found = RandomKickPart(st, mv, rng);
      }
    } while (!found);
    if (mv.course2 == -1)
    { // EL4 port: clear the fields of the absent second leg (left over by failed
      // attempts), as the enumeration does, so that the move compares equal to the
      // enumerated one; they are never read when course2 == -1.
      mv.lecture_index2 = 0;
      mv.period3 = 0;
      mv.room3 = 0;
    }
    return mv;
  }

  bool is_valid(const TT_State& st, const Kick& mv) const
  {
    const Faculty& in = input();
    if (mv.course1 >= in.Courses() || mv.lecture_index1 >= in.CourseVector(mv.course1).Lectures()
        || mv.period1 != st.LecturePeriod(mv.course1, mv.lecture_index1)
        || mv.room1 != static_cast<unsigned>(st(mv.course1, mv.period1))
        || mv.period2 >= in.Periods() || mv.room2 >= in.Rooms()
        || mv.course2 != st.RoomLecture(mv.room2, mv.period2))
      return false;
    if (mv.course2 != -1
        && (mv.lecture_index2 >= in.CourseVector(mv.course2).Lectures()
            || mv.period2 != st.LecturePeriod(mv.course2, mv.lecture_index2)
            || mv.period3 >= in.Periods() || mv.room3 >= in.Rooms()))
      return false;
    if (mv.course2 == -1 && mv.period1 == mv.period2 && mv.room1 == mv.room2)
      return false; // null move
    return FeasibleMoveFixed(st, mv);
  }

  void make_move(TT_State& st, const Kick& mv) const
  {
    if (mv.course2 != -1 && mv.room1 == mv.room3 && mv.period1 == mv.period3)
      st.SwapLectures(mv.course1, mv.lecture_index1, mv.period1, mv.room1,
                      mv.course2, mv.lecture_index2, mv.period2, mv.room2);
    else
    {
      if (mv.course2 != -1)
        st.MoveLecture(mv.course2, mv.lecture_index2, mv.period2, mv.period3, mv.room2, mv.room3);
      st.MoveLecture(mv.course1, mv.lecture_index1, mv.period1, mv.period2, mv.room1, mv.room2);
    }
  }

  bool first_move(const TT_State& st, Kick& mv) const
  {
    const Faculty& in = input();
    mv.course1 = 0;
    while (in.CourseVector(mv.course1).Lectures() == 0) // EL4 port: skip courses without lectures (F5)
      if (++mv.course1 == in.Courses())
        return false;
    mv.lecture_index1 = 0;
    mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
    mv.room1 = st(mv.course1, mv.period1);
    mv.period2 = 0;
    mv.room2 = 0;
    mv.course2 = st.RoomLecture(mv.room2, mv.period2);
    if (mv.course2 != -1)
    {
      mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
      mv.period3 = 0;
      mv.room3 = 0;
    }
    else
    {
      mv.lecture_index2 = 0;
      mv.period3 = 0;
      mv.room3 = 0;
    }
    while (!is_valid(st, mv)) // EL3: FeasibleMove (see F1 below; also skips the null move, which EL3 enumerated)
      if (!AnyNextMove(st, mv))
        return false;
    return true;
  }

  bool next_move(const TT_State& st, Kick& mv) const
  {
    do
      if (!AnyNextMove(st, mv))
        return false;
    while (!is_valid(st, mv));
    return true;
  }

protected:
  template<class RNG>
  void RandomType(const TT_State& st, Kick& mv, RNG& rng) const
  {
    double random_double = rnd::uniform<double>(rng, 0.0, 1.0);
    if (st.MinWorkingDaysViolations() > 0 && random_double < min_working_days_bias)
      mv.type = KickType::MIN_WORKING_DAYS;
    else if (random_double >= min_working_days_bias && random_double < min_working_days_bias + critical_course_bias)
      mv.type = KickType::CRITICAL_COURSE;
    else if (st.StabilityViolations() > 0 && random_double >= min_working_days_bias + critical_course_bias
             && random_double < min_working_days_bias + critical_course_bias + stability_bias)
      mv.type = KickType::STABILITY;
    else
      mv.type = KickType::UNBIASED;

    mv.swap_move = (rnd::uniform<double>(rng, 0.0, 1.0) < swap_bias);
  }

  template<class RNG>
  void RandomFirstLecture(const TT_State& st, Kick& mv, RNG& rng) const
  {
    const Faculty& in = input();
    unsigned i, lecture1;
    unsigned day;

    if (mv.type == KickType::MIN_WORKING_DAYS)
    { // select a biased move: a course with a violation and a move to a new day
      i = rnd::uniform<unsigned>(rng, 0, st.MinWorkingDaysViolations() - 1);
      mv.course1 = st.MinWorkingDaysViolation(i);
      do
      { // search for a lecture in a day with 2+ lectures
        mv.lecture_index1 = rnd::uniform<unsigned>(rng, 0, in.CourseVector(mv.course1).Lectures() - 1);
        mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
        day = mv.period1 / in.PeriodsPerDay();
      } while (st.CourseDailyLectures(mv.course1, day) == 1);
    }
    else if (mv.type == KickType::CRITICAL_COURSE)
    {
      i = rnd::uniform<unsigned>(rng, 0, critical_lectures.size() - 1);
      lecture1 = critical_lectures[i];
      mv.course1 = in.LectureCourse(lecture1);
      mv.lecture_index1 = in.LecturePosition(lecture1);
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
    }
    else if (mv.type == KickType::STABILITY)
    {
      i = rnd::uniform<unsigned>(rng, 0, st.StabilityViolations() - 1);
      mv.course1 = st.StabilityViolation(i);
      mv.lecture_index1 = rnd::uniform<unsigned>(rng, 0, in.CourseVector(mv.course1).Lectures() - 1);
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
    }
    else // mv.type == KickType::UNBIASED
    {
      lecture1 = rnd::uniform<unsigned>(rng, 0, in.TotalLectures() - 1);
      mv.course1 = in.LectureCourse(lecture1);
      mv.lecture_index1 = in.LecturePosition(lecture1);
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
    }
    mv.room1 = st(mv.course1, mv.period1);
  }

  template<class RNG>
  bool RandomTargetSlot(const TT_State& st, Kick& mv, RNG& rng) const
  { // Draw a random new pair <period2,room2> (accept also period2 = period1)
    const Faculty& in = input();
    unsigned i, count = 0;
    unsigned day;
    const unsigned MAX_COUNT = 100; // TODO: rethink the magic number 100

    // Step 1: select mv.period2
    if (mv.type == KickType::MIN_WORKING_DAYS)
    { // in case of min_working_days_bias move, period2 should be toward a day without lectures
      do
      {
        i = rnd::uniform<unsigned>(rng, 0, in.AvailablePeriods(mv.course1) - 1);
        mv.period2 = in.AvailablePeriod(mv.course1, i);
        day = mv.period2 / in.PeriodsPerDay();
        count++;
        if (count == MAX_COUNT)
          return false;
      } // Avoid period2 with two or more conflicts. In case of one conflict, room2 MUST be selected
        // so as to remove the conflict (and period3 should be different from period2)
      while (st.CourseDailyLectures(mv.course1, day) > 0 // includes both st(mv.course1,mv.period2) != -1 and day1 == day2
             || st.CoursePeriodConflicts(mv.course1, mv.period2) > 1);
    }
    else // mv.type == KickType::STABILITY or mv.type == KickType::UNBIASED or mv.type == KickType::CRITICAL_COURSE
    {
      do
      {
        i = rnd::uniform<unsigned>(rng, 0, in.AvailablePeriods(mv.course1) - 1);
        mv.period2 = in.AvailablePeriod(mv.course1, i);
        count++;
        if (count == MAX_COUNT)
          return false;
      } // Avoid period2 with two or more conflicts. In case of one conflict, room2 MUST be selected
        // so as to remove the conflict (and period3 should be different from period2)
      while ((st(mv.course1, mv.period2) != -1 && mv.period2 != mv.period1)
             || st.CoursePeriodConflicts(mv.course1, mv.period2) > 1);
    }

    // Step 2: select course2 and room2
    if (mv.period2 != mv.period1)
    {
      if (st.CoursePeriodConflicts(mv.course1, mv.period2) == 1)
      { // select the room occupied by the conflicting lecture (independently from the bias, which is ignored (OK? FIXME?))
        mv.course2 = st.ConflictingCourse(mv.course1, mv.period2);
        mv.room2 = st(mv.course2, mv.period2);
      }
      else
      { // select a random room
        if (mv.type == KickType::STABILITY)
        {
          do
          {
            mv.room2 = rnd::uniform<unsigned>(rng, 0, in.Rooms() - 1);
          } while (st.CourseRoom(mv.course1, mv.room2) + (mv.room1 != mv.room2) < 2);
        }
        else // mv.type == KickType::UNBIASED or KickType::MIN_WORKING_DAYS or mv.type == KickType::CRITICAL_COURSE
        {
          i = rnd::uniform<unsigned>(rng, 0, in.AdequateRooms(mv.course1) - 1);
          mv.room2 = in.AdequateRoom(mv.course1, i); // select from the list of rooms big enough
        }
        mv.course2 = st.RoomLecture(mv.room2, mv.period2);
      }
    }
    else // select a random room s.t. room2 != room1
    {
      if (mv.type == KickType::STABILITY)
      { // in this case, we ignore the adequate room bias
        do
        {
          mv.room2 = rnd::uniform<unsigned>(rng, 0, in.Rooms() - 1);
        } while (st.CourseRoom(mv.course1, mv.room2) < 1 || mv.room2 == mv.room1);
      }
      else // mv.type == KickType::UNBIASED or ...
      {
        if (in.AdequateRooms(mv.course1) == 1 && in.AdequateRoom(mv.course1, 0) == mv.room1)
          return false;
        do
        {
          i = rnd::uniform<unsigned>(rng, 0, in.AdequateRooms(mv.course1) - 1);
          mv.room2 = in.AdequateRoom(mv.course1, i);
        } while (mv.room2 == mv.room1);
      }
      mv.course2 = st.RoomLecture(mv.room2, mv.period2);
    }
    return true;
  }

  template<class RNG>
  bool RandomKickPart(const TT_State& st, Kick& mv, RNG& rng) const
  { // Create the second leg of the move (if mv.course2 == -1), otherwise the move is complete
    const Faculty& in = input();
    unsigned i, count = 0;
    const unsigned MAX_COUNT = 100;
    mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
    if (mv.swap_move
        && in.Available(mv.course2, mv.period1)
        && (st(mv.course2, mv.period1) == -1 || mv.period1 == mv.period2)
        && !SwapCreatesConflict(st, mv))
    { // do a swap move
      mv.period3 = mv.period1;
      mv.room3 = mv.room1;
    }
    else
    {
      do
      {
        i = rnd::uniform<unsigned>(rng, 0, in.AvailablePeriods(mv.course2) - 1);
        mv.period3 = in.AvailablePeriod(mv.course2, i);
        i = rnd::uniform<unsigned>(rng, 0, in.AdequateRooms(mv.course2) - 1);
        mv.room3 = in.AdequateRoom(mv.course2, i); // select from the list of rooms big enough
        count++;
        if (count == MAX_COUNT)
          return false;
      } while (st.RoomLecture(mv.room3, mv.period3) != -1
               || KickCreatesConflict(st, mv));
    }
    return true;
  }

  bool KickCreatesConflict(const TT_State& st, const Kick& mv) const
  {
    // the second leg of the move creates a conflict in the following cases:
    // 1. It creates 2 or more conflicts
    // 2. It creates 1 conflict, and the conflict does not disappear with the first leg
    // 3. course2 already has a lecture in period 3 (with period2 != period3)
    // 4. course1 and course2 are in conflict and course2 is not moved (period2 = period3)
    const Faculty& in = input();
    return (st.CoursePeriodConflicts(mv.course2, mv.period3) > 1)
      || (st.CoursePeriodConflicts(mv.course2, mv.period3) == 1
          && !(in.Conflict(mv.course1, mv.course2) && mv.period1 == mv.period3)) // (...) = the conflict goes away
      || (mv.period2 != mv.period3 && st(mv.course2, mv.period3) != -1)
      || (in.Conflict(mv.course1, mv.course2) && mv.period2 == mv.period3);
  }

  bool SwapCreatesConflict(const TT_State& st, const Kick& mv) const
  {
    // the second leg (swap) of the move creates a conflict in the following cases:
    // 1. It creates 2 or more conflicts
    // 2. It creates 1 conflict, and the conflict does not disapper with the first leg
    const Faculty& in = input();
    return (st.CoursePeriodConflicts(mv.course2, mv.period1) > 1)
      || (st.CoursePeriodConflicts(mv.course2, mv.period1) == 1 && !(in.Conflict(mv.course1, mv.course2)));
  }

  bool FeasibleMove(const TT_State& st, const Kick& mv) const
  { // NOTE: not used by RandomMove (for efficiency), only by FirstMove/NextMove
    const Faculty& in = input();
    if (!in.Available(mv.course1, mv.period2)
        || (mv.period1 != mv.period2 && st(mv.course1, mv.period2) != -1)
        || (st.CoursePeriodConflicts(mv.course1, mv.period2) > 1)
        || (st.CoursePeriodConflicts(mv.course1, mv.period2) == 1
            && !(mv.course2 != -1 && in.Conflict(mv.course1, mv.course2) && mv.period2 != mv.period3)))
      // condition for the conflict to disappear
      return false;

    if (mv.course2 != -1)
    {
      if (mv.course1 == static_cast<unsigned>(mv.course2)
          || !in.Available(mv.course2, mv.period3)
          || (mv.period2 != mv.period3 && st(mv.course2, mv.period3) != -1)
          || (st.RoomLecture(mv.room3, mv.period3) != -1 || (mv.period3 == mv.period1 && mv.room3 == mv.room1))
          || (st.CoursePeriodConflicts(mv.course2, mv.period3) > 1)
          || (st.CoursePeriodConflicts(mv.course2, mv.period3) == 1
              && !(in.Conflict(mv.course1, mv.course2) && mv.period1 == mv.period3))
          || (in.Conflict(mv.course1, mv.course2) && mv.period2 == mv.period3))
        return false;
    }
    return true;
  }

  // AUDIT FINDING (F1): the EL3 FeasibleMove above rejects every swap Kick
  // (period3 == period1 && room3 == room1), which RandomMove generates with
  // probability swap_bias: the clause `(st.RoomLecture(mv.room3,mv.period3) != -1
  // || (mv.period3 == mv.period1 && mv.room3 == mv.room1))` means "the target slot
  // of the second leg is occupied, or it is the slot of lecture 1", while the slot
  // of lecture 1 is the one that the first leg frees. EL3 used FeasibleMove only in
  // the enumeration (FirstMove/NextMove, i.e. the tester), which therefore missed
  // the swaps. The port keeps FeasibleMove as it was and uses this corrected copy
  // for is_valid and for the enumeration; the random moves (the search) are
  // unchanged.
  bool FeasibleMoveFixed(const TT_State& st, const Kick& mv) const
  {
    const Faculty& in = input();
    if (!in.Available(mv.course1, mv.period2)
        || (mv.period1 != mv.period2 && st(mv.course1, mv.period2) != -1)
        || (st.CoursePeriodConflicts(mv.course1, mv.period2) > 1)
        || (st.CoursePeriodConflicts(mv.course1, mv.period2) == 1
            && !(mv.course2 != -1 && in.Conflict(mv.course1, mv.course2) && mv.period2 != mv.period3)))
      return false;

    if (mv.course2 != -1)
    {
      if (mv.course1 == static_cast<unsigned>(mv.course2)
          || !in.Available(mv.course2, mv.period3)
          || (mv.period2 != mv.period3 && st(mv.course2, mv.period3) != -1)
          || (st.RoomLecture(mv.room3, mv.period3) != -1 && !(mv.period3 == mv.period1 && mv.room3 == mv.room1))
          || (st.CoursePeriodConflicts(mv.course2, mv.period3) > 1)
          || (st.CoursePeriodConflicts(mv.course2, mv.period3) == 1
              && !(in.Conflict(mv.course1, mv.course2) && mv.period1 == mv.period3))
          || (in.Conflict(mv.course1, mv.course2) && mv.period2 == mv.period3))
        return false;
    }
    return true;
  }

  bool AnyNextMove(const TT_State& st, Kick& mv) const
  {
    const Faculty& in = input();
    if (mv.course2 != -1)
    {
      if (mv.room3 < in.Rooms() - 1)
      {
        mv.room3++;
        return true;
      }
      else if (mv.period3 < in.Periods() - 1)
      {
        mv.period3++;
        mv.room3 = 0;
        return true;
      }
    }
    // both branches lead here
    if (mv.room2 < in.Rooms() - 1)
    {
      mv.room2++;
      mv.course2 = st.RoomLecture(mv.room2, mv.period2);
      if (mv.course2 != -1)
        mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
      else
        mv.lecture_index2 = 0;
      mv.period3 = 0;
      mv.room3 = 0;
      return true;
    }
    else if (mv.period2 < in.Periods() - 1)
    {
      mv.period2++;
      mv.room2 = 0;
      mv.course2 = st.RoomLecture(mv.room2, mv.period2);
      if (mv.course2 != -1)
        mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
      else
        mv.lecture_index2 = 0;
      mv.period3 = 0;
      mv.room3 = 0;
      return true;
    }
    else if (mv.lecture_index1 < in.CourseVector(mv.course1).Lectures() - 1)
    {
      mv.lecture_index1++;
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
      mv.room1 = st(mv.course1, mv.period1);
      mv.period2 = 0;
      mv.room2 = 0;
      mv.course2 = st.RoomLecture(mv.room2, mv.period2);
      if (mv.course2 != -1)
        mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
      else
        mv.lecture_index2 = 0;
      mv.period3 = 0;
      mv.room3 = 0;
      return true;
    }
    else if (mv.course1 < in.Courses() - 1)
    {
      do // EL4 port: skip courses without lectures (F5)
        if (++mv.course1 == in.Courses())
          return false;
      while (in.CourseVector(mv.course1).Lectures() == 0);
      mv.lecture_index1 = 0;
      mv.period1 = st.LecturePeriod(mv.course1, mv.lecture_index1);
      mv.room1 = st(mv.course1, mv.period1);
      mv.period2 = 0;
      mv.room2 = 0;
      mv.course2 = st.RoomLecture(mv.room2, mv.period2);
      if (mv.course2 != -1)
        mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
      else
        mv.lecture_index2 = 0;
      mv.period3 = 0;
      mv.room3 = 0;
      return true;
    }
    return false;
  }

  double min_working_days_bias;
  double critical_course_bias;
  double stability_bias;
  double swap_bias;
  vector<unsigned> critical_courses, critical_lectures; // EL3: in Faculty
};

class KickDeltaRoomCapacity : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State&, const Kick& mv) const
  {
    const Faculty& in = input();
    int cost = 0;
    if (in.RoomVector(mv.room1).Capacity() < in.CourseVector(mv.course1).Students())
      cost -= in.CourseVector(mv.course1).Students() - in.RoomVector(mv.room1).Capacity();
    if (in.RoomVector(mv.room2).Capacity() < in.CourseVector(mv.course1).Students())
      cost += in.CourseVector(mv.course1).Students() - in.RoomVector(mv.room2).Capacity();
    if (mv.course2 != -1)
    {
      if (in.RoomVector(mv.room2).Capacity() < in.CourseVector(mv.course2).Students())
        cost -= in.CourseVector(mv.course2).Students() - in.RoomVector(mv.room2).Capacity();
      if (in.RoomVector(mv.room3).Capacity() < in.CourseVector(mv.course2).Students())
        cost += in.CourseVector(mv.course2).Students() - in.RoomVector(mv.room3).Capacity();
    }
    return cost;
  }
};

class KickDeltaMinWorkingDays : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const Kick& mv) const
  {
    const Faculty& in = input();
    int cost = 0;
    unsigned day1 = mv.period1 / in.PeriodsPerDay();
    unsigned day2 = mv.period2 / in.PeriodsPerDay();

    if (day1 != day2)
    {
      if (st.WorkingDays(mv.course1) <= in.CourseVector(mv.course1).MinWorkingDays()
          && st.CourseDailyLectures(mv.course1, day1) == 1
          && st.CourseDailyLectures(mv.course1, day2) >= 1)
        cost++;
      else if (st.WorkingDays(mv.course1) < in.CourseVector(mv.course1).MinWorkingDays()
               && st.CourseDailyLectures(mv.course1, day1) > 1
               && st.CourseDailyLectures(mv.course1, day2) == 0)
        cost--;
    }

    if (mv.course2 != -1)
    {
      unsigned day3 = mv.period3 / in.PeriodsPerDay();
      if (day2 != day3)
      {
        if (st.WorkingDays(mv.course2) <= in.CourseVector(mv.course2).MinWorkingDays()
            && st.CourseDailyLectures(mv.course2, day2) == 1
            && st.CourseDailyLectures(mv.course2, day3) >= 1)
          cost++;
        else if (st.WorkingDays(mv.course2) < in.CourseVector(mv.course2).MinWorkingDays()
                 && st.CourseDailyLectures(mv.course2, day2) > 1
                 && st.CourseDailyLectures(mv.course2, day3) == 0)
          cost--;
      }
    }
    return cost;
  }
};

class KickDeltaIsolatedLectures : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const Kick& mv) const
  {
    const Faculty& in = input();
    TT_State& st1 = const_cast<TT_State&>(st); // force constness of st
    unsigned i, g;
    int cost = 0;

    // period1 == period2 and period2 == period3 are forbidden (no need to consider them here)
    if (mv.course2 == -1)
    {
      if (mv.period1 == mv.period2)
        return 0;
      for (i = 0; i < in.CourseCurricula(mv.course1); i++)
      {
        g = in.CourseCurriculum(mv.course1, i);
        cost += st.IsolatedLecturesRemoveCost(g, mv.period1);
        st1.DecCurriculumPeriodLectures(g, mv.period1);
        cost += st.IsolatedLecturesAddCost(g, mv.period2);
        st1.IncCurriculumPeriodLectures(g, mv.period1);
      }
    }
    else
    {
      for (i = 0; i < in.CourseCurricula(mv.course1); i++)
      {
        g = in.CourseCurriculum(mv.course1, i);
        if (in.CurriculumMember(mv.course2, g))
        { // treat it as a single movement from mv.period1 to mv.period3
          cost += st.IsolatedLecturesRemoveCost(g, mv.period1);
          st1.DecCurriculumPeriodLectures(g, mv.period1);
          cost += st.IsolatedLecturesAddCost(g, mv.period3);
          st1.IncCurriculumPeriodLectures(g, mv.period1);
        }
        else
        {
          cost += st.IsolatedLecturesRemoveCost(g, mv.period1);
          st1.DecCurriculumPeriodLectures(g, mv.period1);
          cost += st.IsolatedLecturesAddCost(g, mv.period2);
          st1.IncCurriculumPeriodLectures(g, mv.period1);
        }
      }
      for (i = 0; i < in.CourseCurricula(mv.course2); i++)
      {
        g = in.CourseCurriculum(mv.course2, i);
        if (in.CurriculumMember(mv.course1, g))
          continue; // already taken care of in the for-loop above
        cost += st.IsolatedLecturesRemoveCost(g, mv.period2);
        st1.DecCurriculumPeriodLectures(g, mv.period2);
        cost += st.IsolatedLecturesAddCost(g, mv.period3);
        st1.IncCurriculumPeriodLectures(g, mv.period2);
      }
    }
    return cost;
  }
};

class KickDeltaRoomStability : public easylocal::input_base<Faculty>
{
public:
  using input_base::input_base;
  int delta_evaluate(const TT_State& st, const Kick& mv) const
  {
    int cost = 0;

    if (mv.room1 != mv.room2)
    {
      if (st.CourseRoom(mv.course1, mv.room1) == 1)
        cost--;
      if (st.CourseRoom(mv.course1, mv.room2) == 0)
        cost++;
    }

    if (mv.course2 != -1 && mv.room2 != mv.room3)
    {
      if (st.CourseRoom(mv.course2, mv.room2) == 1)
        cost--;
      if (st.CourseRoom(mv.course2, mv.room3) == 0)
        cost++;
    }
    return cost;
  }
};

} // namespace ctt

#endif
