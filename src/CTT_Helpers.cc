// File CTT_Helpers.cc
#include "CTT_Helpers.hh"

void TT_SolutionManager::RandomState(TT_State& st) 
{
  while (!TryRandomState(st))
    ;
  st.UpdateRedundantStateData();
} 

bool TT_SolutionManager::TryRandomState(TT_State& st) 
{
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
            i = Random::Uniform<unsigned>(0,in.AvailablePeriods(c)-1);
            p = in.AvailablePeriod(c,i);
            r = Random::Uniform<unsigned>(0,in.Rooms()-1);
            tries++;
          }
          while ((st(c,p) != -1 || st.RoomLecture(r,p) != -1) && tries < MAX_TRIES);
          if ((st(c,p) != -1 || st.RoomLecture(r,p) != -1)) 
             return false;
          st(c,p) = r;
          st.SetRoomLecture(r,p,c);
        }
    }
  return true;
} 

bool TT_SolutionManager::CheckConsistency(const TT_State& st) const 
{ // check conflicts (TODO: add other checks):
  unsigned c1, c2, p, i;
  for (c1 = 0; c1 < in.Courses(); c1++)
    for (i = 0; i < in.CourseConflicts(c1); i++)
      {
        c2 = in.CourseConflict(c1,i);
        if (c2 > c1) // don't count twice
          for (p = 0; p < in.Periods(); p++)
            if (st(c1,p) != -1 && st(c2,p) != -1)
            {
              cerr << "Courses " << in.CourseVector(c1).Name() << '/' << c1
                   << " and " <<  in.CourseVector(c2).Name() << '/' << c2
                   << " have a lecture at period " << p << endl;
              return false;
            }
      }
  return true;
}

int Conflicts::ComputeCost(const TT_State& st) const
{ // TODO: improve efficiency by using course_period_conflicts
  unsigned c1, c2, p, i, cost = 0;
  for (c1 = 0; c1 < in.Courses(); c1++)
    for (i = 0; i < in.CourseConflicts(c1); i++)
      {
        c2 = in.CourseConflict(c1,i);
        if (c2 > c1) // don't count twice
          for (p = 0; p < in.Periods(); p++)
            if (st(c1,p) != -1 && st(c2,p) != -1)
              cost++;
      }
  return cost;
}
          
void Conflicts::PrintViolations(const TT_State& st, ostream& os) const
{
  unsigned c1, c2, p;
  for (c1 = 0; c1 < in.Courses(); c1++)
    for (c2 = c1+1; c2 < in.Courses(); c2++)
      if (in.Conflict(c1,c2))
        {
          for (p = 0; p < in.Periods(); p++)
            if (st(c1,p) != -1 && st(c2,p) != -1)
              os << "Courses " << in.CourseVector(c1).Name() << " and " 
                 <<  in.CourseVector(c2).Name() << " have both a lecture at " 
                 << p << endl;
        }
}

int RoomCapacity::ComputeCost(const TT_State& st) const
{
  unsigned c, p, i, cost = 0;
  int r;
  for (c = 0; c < in.Courses(); c++)
    for (i = 0; i < in.CourseVector(c).Lectures(); i++)
      {
        p = st.LecturePeriod(c,i);
        r = st(c,p);
        if (in.RoomVector(r).Capacity() < in.CourseVector(c).Students())
          cost += in.CourseVector(c).Students() - in.RoomVector(r).Capacity();
      }
  return cost;
}

void RoomCapacity::PrintViolations(const TT_State& st, ostream& os) const
{
  unsigned c, p;
  int r;
  for (c = 0; c < in.Courses(); c++)
    for (p = 0; p < in.Periods(); p++)
      {
        r = st(c,p);
        if (r != -1 && in.RoomVector(r).Capacity() < in.CourseVector(c).Students())
          os << "Room " << in.RoomVector(r).Name() << " too small (by " 
             << in.CourseVector(c).Students() - in.RoomVector(r).Capacity() 
             << ") for course " 
             << in.CourseVector(c).Name() << " in period " 
             << p << endl;
      }
}

int MinWorkingDays::ComputeCost(const TT_State& st) const
{
  unsigned c, cost = 0;
  for (c = 0; c < in.Courses(); c++)
    if (st.WorkingDays(c) < in.CourseVector(c).MinWorkingDays())
      cost += in.CourseVector(c).MinWorkingDays() - st.WorkingDays(c);
  return cost;  
}

void MinWorkingDays::PrintViolations(const TT_State& st, ostream& os) const
{
  unsigned c;
  for (c = 0; c < in.Courses(); c++)
    if (st.WorkingDays(c) < in.CourseVector(c).MinWorkingDays())
      os << "The course " << in.CourseVector(c).Name() << " has only " << st.WorkingDays(c)
         << " days of lecture (the minimum is " << in.CourseVector(c).MinWorkingDays() 
         << ")" << endl;
}

int IsolatedLectures::ComputeCost(const TT_State& st) const
{
  unsigned g, p, cost = 0, ppd = in.PeriodsPerDay();

  for (g = 0; g < in.Curricula(); g++)
  {
    for (p = 0; p < in.Periods(); p++)
      if (st.CurriculumPeriodLectures(g,p) > 0)
      {
        if (p % ppd == 0)
        { 
          if (st.CurriculumPeriodLectures(g,p+1) == 0)
             cost += st.CurriculumPeriodLectures(g,p);
        }
        else if (p % ppd == ppd-1)
        {
          if (st.CurriculumPeriodLectures(g,p-1) == 0)
            cost += st.CurriculumPeriodLectures(g,p);
        } 
        else 
        {
          if (st.CurriculumPeriodLectures(g,p+1) == 0 && st.CurriculumPeriodLectures(g,p-1) == 0)
            cost += st.CurriculumPeriodLectures(g,p);
        }
      }
  }
  return cost;
}

void IsolatedLectures::PrintViolations(const TT_State& st, ostream& os) const
{
  unsigned g, p, ppd = in.PeriodsPerDay();

  for (g = 0; g < in.Curricula(); g++)
  {
    for (p = 0; p < in.Periods(); p++)
      if (st.CurriculumPeriodLectures(g,p) > 0)
      {
        if (p % ppd == 0)
        { 
          if (st.CurriculumPeriodLectures(g,p+1) == 0)
             os << "The curriculum " << in.CurriculaVector(g).Name() 
                << " has an isolated lecture at period " << p << "(first of the day)" << endl;
        }
        else if (p % ppd == ppd-1)
        {
          if (st.CurriculumPeriodLectures(g,p-1) == 0)
             os << "The curriculum " << in.CurriculaVector(g).Name() 
                << " has an isolated lecture at period " << p << "(last of the day)" << endl;
        } 
        else 
        {
          if (st.CurriculumPeriodLectures(g,p+1) == 0 && st.CurriculumPeriodLectures(g,p-1) == 0)
             os << "The curriculum " << in.CurriculaVector(g).Name() 
                << " has an isolated lecture at period " << p << "(middle of the day)" << endl;
        }
      }
  }
}

int RoomStability::ComputeCost(const TT_State& st) const
{
  unsigned c, l, l1, cost = 0, rooms;

  for (c = 0; c < in.Courses(); c++)
  {
    rooms = 0; // number of rooms used by course c
    for (l = 0; l < in.CourseVector(c).Lectures(); l++)
    {
      for (l1 = 0; l1 < l; l1++)
        if (st.LectureRoom(c,l1) == st.LectureRoom(c,l))
          break;
      if (l1 == l)
        rooms++;
    }
    cost += rooms - 1;
  }
  return cost;
}

void RoomStability::PrintViolations(const TT_State& st, ostream& os) const
{
  unsigned c, l, l1, rooms;

  for (c = 0; c < in.Courses(); c++)
  {
    rooms = 0; // number of rooms used by course c
    for (l = 0; l < in.CourseVector(c).Lectures(); l++)
    {
      for (l1 = 0; l1 < l; l1++)
        if (st.LectureRoom(c,l1) == st.LectureRoom(c,l))
          break;
      if (l1 == l)
        rooms++;
    }
    if (rooms > 1)
      os << "The course " << in.CourseVector(c).Name() << " uses " 
         << rooms << " different rooms " << endl;
  }
}

// MoveLecture Neighborhood Explorer Methods for the Initial solution procedure
MoveLecture::MoveLecture()
{
  course = 0;
  from_index = 0;
  from = 0;
  to = 0;
  old_room = 0;
  new_room = 0;
}

bool operator==(const MoveLecture& mv1, const MoveLecture& mv2)
{
  return mv1.course == mv2.course 
    && mv1.from_index == mv2.from_index
    && mv1.to == mv2.to
    && mv1.new_room == mv2.new_room;
}

bool operator!=(const MoveLecture& mv1, const MoveLecture& mv2)
{
  return mv1.course != mv2.course 
    || mv1.from_index != mv2.from_index
    || mv1.to != mv2.to
    || mv1.new_room != mv2.new_room;
}

bool operator<(const MoveLecture& mv1, const MoveLecture& mv2)
{
  return (mv1.course < mv2.course)
    || (mv1.course == mv2.course && mv1.from_index < mv2.from_index)
    || (mv1.course == mv2.course && mv1.from_index == mv2.from_index && mv1.to < mv2.to)
    || (mv1.course == mv2.course && mv1.from_index == mv2.from_index && mv1.to == mv2.to && mv1.new_room < mv2.new_room);
}

istream& operator>>(istream& is, MoveLecture& mv)
{
  char ch; 
  return is >> mv.course >> ch >> mv.from >> ch >> ch >> mv.to >> ch >> mv.old_room >> ch >> mv.new_room;
}

ostream& operator<<(ostream& os, const MoveLecture& mv)
{
  return os << mv.course << ':' << mv.from << "->" << mv.to << "|" << mv.old_room << "-" << mv.new_room;
}

void TT_MoveLectureNeighborhoodExplorer::RandomMove(const TT_State& st, MoveLecture& mv) const
{
  unsigned lecture, i;
  do 
  { // NOTE: with RoomOccupation removed, the first random must be in the loop (it was outside before), for the risk of infinite loop
    lecture = Random::Uniform<unsigned>(0,in.TotalLectures()-1);
    mv.course = in.LectureCourse(lecture);
    mv.from_index = in.LecturePosition(lecture);  
    mv.from = st.LecturePeriod(mv.course,mv.from_index);
  
    mv.old_room = st(mv.course,mv.from);
    i = Random::Uniform<unsigned>(0,in.AvailablePeriods(mv.course) - 1);
    mv.to = in.AvailablePeriod(mv.course, i);
    if (mv.to == mv.from)
    {
      mv.new_room = Random::Uniform<unsigned>(0,in.Rooms()-2);
      if (mv.new_room >= mv.old_room)	
        mv.new_room++;
    }
    else
      mv.new_room = Random::Uniform<unsigned>(0,in.Rooms()-1);
  }
  while ((st(mv.course,mv.to) != -1 && mv.to != mv.from) || st.RoomLecture(mv.new_room, mv.to) != -1 
         || !in.Available(mv.course,mv.to)); 
} 

void TT_MoveLectureNeighborhoodExplorer::FirstMove(const TT_State& st, MoveLecture& mv) const
{
  mv.course = 0;
  FirstFromPeriod(st,mv);
  mv.old_room = st(mv.course,mv.from);
  FirstToPeriod(st,mv);
  FirstNewRoom(st,mv);
}

bool TT_MoveLectureNeighborhoodExplorer::NextMove(const TT_State& st, MoveLecture& mv) const 
{ 
  do
    if (!AnyNextMove(st,mv))
      return false;
  while (!FeasibleMove(st,mv));
  return true;
}

bool TT_MoveLectureNeighborhoodExplorer::AnyNextMove(const TT_State& st, MoveLecture& mv) const
{
  if (NextNewRoom(st,mv))
    return true;
  else if (NextToPeriod(st,mv))
  {
    FirstNewRoom(st,mv);
    return true;
  }
  else if (NextFromPeriod(st,mv))
  {
    mv.old_room = st(mv.course,mv.from);
    FirstToPeriod(st,mv);
    FirstNewRoom(st,mv);
    return true;
  }
  else if (mv.course < in.Courses() - 1)
  {
    mv.course++;
    FirstFromPeriod(st,mv);
    mv.old_room = st(mv.course,mv.from);
    FirstToPeriod(st,mv);
    FirstNewRoom(st,mv);
    return true;
  }
  else
    return false;
}

bool TT_MoveLectureNeighborhoodExplorer::FeasibleMove(const TT_State& st, const MoveLecture& mv) const
{
  return (st(mv.course,mv.to) == -1 || mv.to == mv.from) 
    && st.RoomLecture(mv.new_room,mv.to) == -1
    && in.Available(mv.course,mv.to)
    && (mv.new_room != mv.old_room || mv.to != mv.from); 
} 

void TT_MoveLectureNeighborhoodExplorer::MakeMove(TT_State& st, const MoveLecture& mv) const
{
  st.MoveLecture(mv.course, mv.from_index, mv.from, mv.to, mv.old_room, mv.new_room);
}  

void TT_MoveLectureNeighborhoodExplorer::FirstNewRoom(const TT_State& st, MoveLecture& mv) const
{
  if (mv.from != mv.to)
    mv.new_room = 0;
  else
    if (mv.old_room == 0)
      mv.new_room = 1;
    else
      mv.new_room = 0;
}

void TT_MoveLectureNeighborhoodExplorer::FirstToPeriod(const TT_State& st, MoveLecture& mv) const
{
  mv.to = 0;
  while ((st(mv.course,mv.to) != -1 &&  mv.to != mv.from) || !in.Available(mv.course,mv.to))
    mv.to++;
}

void TT_MoveLectureNeighborhoodExplorer::FirstFromPeriod(const TT_State& st, MoveLecture& mv)const 
{
  mv.from_index = 0;
  mv.from = st.LecturePeriod(mv.course,mv.from_index);
}

bool TT_MoveLectureNeighborhoodExplorer::NextNewRoom(const TT_State& st, MoveLecture& mv) const
{
  mv.new_room++;
  if (mv.new_room == mv.old_room && mv.from == mv.to) // skip null moves
    mv.new_room++;
  return mv.new_room < in.Rooms();
}

bool TT_MoveLectureNeighborhoodExplorer::NextToPeriod(const TT_State& st, MoveLecture& mv) const
{
  do
  {
    mv.to++;
    if (mv.to == in.Periods()) return false;
  }
  while ((st(mv.course,mv.to) != -1 && mv.to != mv.from) 
         || !in.Available(mv.course,mv.to));
  return true;
}

bool TT_MoveLectureNeighborhoodExplorer::NextFromPeriod(const TT_State& st, MoveLecture& mv) const
{
  mv.from_index++;
  if (mv.from_index == in.CourseVector(mv.course).Lectures())
    return false;
  else
  {
    mv.from = st.LecturePeriod(mv.course,mv.from_index);
    return true;
  }
}

int MoveLectureDeltaConflicts::ComputeDeltaCost(const TT_State& st, const MoveLecture& mv) const
{
  return st.CoursePeriodConflicts(mv.course,mv.to) - st.CoursePeriodConflicts(mv.course,mv.from);
}

int MoveLectureDeltaRoomCapacity::ComputeDeltaCost(const TT_State& st, const MoveLecture& mv) const
{
  int cost = 0;
  if (in.RoomVector(mv.old_room).Capacity() < in.CourseVector(mv.course).Students())
    cost -= in.CourseVector(mv.course).Students() - in.RoomVector(mv.old_room).Capacity();
  if (in.RoomVector(mv.new_room).Capacity() < in.CourseVector(mv.course).Students())
    cost += in.CourseVector(mv.course).Students() - in.RoomVector(mv.new_room).Capacity();
  return cost;
}

int MoveLectureDeltaMinWorkingDays::ComputeDeltaCost(const TT_State& st, 
                                                     const MoveLecture& mv) const
{
  unsigned from_day = mv.from / in.PeriodsPerDay();
  unsigned to_day = mv.to / in.PeriodsPerDay();

  if (from_day == to_day)
    return 0;
  if (st.WorkingDays(mv.course) <= in.CourseVector(mv.course).MinWorkingDays()
      && st.CourseDailyLectures(mv.course,from_day) == 1
      && st.CourseDailyLectures(mv.course,to_day) >= 1)
    return 1;
  if (st.WorkingDays(mv.course) < in.CourseVector(mv.course).MinWorkingDays()
      && st.CourseDailyLectures(mv.course,from_day) > 1
      && st.CourseDailyLectures(mv.course,to_day) == 0)
    return -1;
  return 0;
}

int MoveLectureDeltaIsolatedLectures::ComputeDeltaCost(const TT_State& st, const MoveLecture& mv) const
{
  // simulate partially the move, compute the cost, and undo the simulation
  // (it is complex to do it without the simulation)
  TT_State& st1 = const_cast<TT_State&>(st); // force constness of st

  unsigned a, g;
  int cost = 0;

  if (mv.from == mv.to) return 0;
  for (a = 0; a < in.CourseCurricula(mv.course); a++)
  {
    g = in.CourseCurriculum(mv.course,a);
    cost += st.IsolatedLecturesRemoveCost(g,mv.from);
    // simulate the removal from mv.from (then undo it),
    // because it might interfere with the add cost in mv.to
    st1.DecCurriculumPeriodLectures(g,mv.from);
    cost += st.IsolatedLecturesAddCost(g,mv.to);
    // undo the removal
    st1.IncCurriculumPeriodLectures(g,mv.from);
  }
  return cost;
}

int MoveLectureDeltaRoomStability::ComputeDeltaCost(const TT_State& st, const MoveLecture& mv) const
{ 
  int cost = 0;

  if (mv.old_room == mv.new_room) return 0;
  if (st.CourseRoom(mv.course,mv.old_room) == 1)
    cost--;
  if (st.CourseRoom(mv.course,mv.new_room) == 0) 
    cost++;
  return cost;
}

/*****************************************************************************
 * SwapLectures Neighborhood Explorer Methods
 *****************************************************************************/

bool operator==(const SwapLectures& mv1, const SwapLectures& mv2)
{
  return mv1.course1 == mv2.course1 
    && mv1.period1 == mv2.period1
    && mv1.room1 == mv2.room1
    && mv1.lecture_index1 == mv2.lecture_index1
    && mv1.course2 == mv2.course2 
    && mv1.period2 == mv2.period2
    && mv1.room2 == mv2.room2
    && mv1.lecture_index2 == mv2.lecture_index2;   
}

bool operator!=(const SwapLectures& mv1, const SwapLectures& mv2)
{
  return mv1.course1 != mv2.course1 
    || mv1.period1 != mv2.period1
    || mv1.room1 != mv2.room1
    || mv1.lecture_index1 != mv2.lecture_index1
    || mv1.course2 != mv2.course2 
    || mv1.period2 != mv2.period2
    || mv1.room2 != mv2.room2
    || mv1.lecture_index2 != mv2.lecture_index2;
}

bool operator<(const SwapLectures& mv1, const SwapLectures& mv2)
{
  return (mv1.course1 < mv2.course1)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 < mv2.period1)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 < mv2.lecture_index1)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 < mv2.course2)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 &&  mv1.period2 < mv2.period2)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 &&  mv1.period2 == mv2.period2 && mv1.lecture_index2 < mv2.lecture_index2);
    
}
istream& operator>>(istream& is, SwapLectures& mv)
{ 
  throw runtime_error("Operator >> for move Swap not implemented yet!");
  return is;
}

ostream& operator<<(ostream& os, const SwapLectures& mv)
{
  return os << mv.course1 << ':' << mv.period1 << '|' <<  mv.room1 << "<->" 
      	    << mv.course2 << ':' << mv.period2 << '|' <<  mv.room2;
}

void TT_SwapLecturesNeighborhoodExplorer::RandomMove(const TT_State& st, SwapLectures& mv) const 
{
  unsigned lecture1, lecture2; 
  do 
  {
    lecture1 = Random::Uniform<unsigned>(0,in.TotalLectures()-1);
    lecture2 = Random::Uniform<unsigned>(0,in.TotalLectures()-1);
    mv.course1 = in.LectureCourse(lecture1);
    mv.lecture_index1 = in.LecturePosition(lecture1);
    mv.course2 = in.LectureCourse(lecture2);
    mv.lecture_index2 = in.LecturePosition(lecture2);
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
    mv.period2 = st.LecturePeriod(mv.course2,mv.lecture_index2);
  }
  while (mv.course1 == mv.course2 || !in.Available(mv.course1,mv.period2) || !in.Available(mv.course2,mv.period1)
	 || st(mv.course1,mv.period2) != -1 || st(mv.course2,mv.period1) != -1); 

  if (mv.course1 > mv.course2)
  {
    swap(mv.course1,mv.course2);
    swap(mv.period1,mv.period2);
    swap(mv.lecture_index1,mv.lecture_index2);
  }
  mv.room1 = st(mv.course1,mv.period1);
  mv.room2 = st(mv.course2,mv.period2);
} 

bool TT_SwapLecturesNeighborhoodExplorer::FeasibleMove(const TT_State& st, const SwapLectures& mv) const
{
  return in.Available(mv.course1,mv.period2) 
    && in.Available(mv.course2,mv.period1) 
    && st(mv.course1,mv.period2) == -1 
    && st(mv.course2,mv.period1) == -1;
} 

void TT_SwapLecturesNeighborhoodExplorer::MakeMove(TT_State& st, const SwapLectures& mv) const
{
  st.SwapLectures(mv.course1, mv.lecture_index1, mv.period1, mv.room1, 
                  mv.course2, mv.lecture_index2, mv.period2, mv.room2);
}  

void TT_SwapLecturesNeighborhoodExplorer::FirstMove(const TT_State& st, SwapLectures& mv)  const
{ 
  mv.course1 = 0;
  while (!FirstPeriod1(st,mv))
    mv.course1++;
}

bool TT_SwapLecturesNeighborhoodExplorer::NextMove(const TT_State& st, SwapLectures& mv) const 
{ 
  if (NextPeriod2(st,mv))
    return true;
  else if (NextCourse2(st,mv))
    return true;
  else if (NextPeriod1(st,mv))
    return true;
  else 
  {
    do 
	     mv.course1++;
    while (mv.course1 < in.Courses() - 1 && !FirstPeriod1(st,mv)); // skip the last course
    return mv.course1 < in.Courses() - 1; 
  }
}

bool TT_SwapLecturesNeighborhoodExplorer::FirstPeriod2(const TT_State& st, SwapLectures& mv) const
{
  mv.lecture_index2 = 0;
  mv.period2 = st.LecturePeriod(mv.course2,mv.lecture_index2);

  while (st(mv.course1,mv.period2) != -1 || !in.Available(mv.course1,mv.period2))
  {
    mv.lecture_index2++;
    if (mv.lecture_index2 == in.CourseVector(mv.course2).Lectures())
	    return false;
    mv.period2 = st.LecturePeriod(mv.course2,mv.lecture_index2);
  }
  mv.room2 = st(mv.course2,mv.period2);
  return true;
}

bool TT_SwapLecturesNeighborhoodExplorer::NextPeriod2(const TT_State& st, SwapLectures& mv)  const
{
  do
  {
    mv.lecture_index2++;
    if (mv.lecture_index2 == in.CourseVector(mv.course2).Lectures())
	    return false;
    else
	    mv.period2 = st.LecturePeriod(mv.course2,mv.lecture_index2);
  }
  while (st(mv.course1,mv.period2) != -1 || !in.Available(mv.course1,mv.period2));
  mv.room2 = st(mv.course2,mv.period2);      
  return true;
}

bool TT_SwapLecturesNeighborhoodExplorer::FirstCourse2(const TT_State& st, SwapLectures& mv) const
{
  mv.course2 = mv.course1 + 1;
  while (st(mv.course2,mv.period1) != -1 || !in.Available(mv.course2,mv.period1) || !FirstPeriod2(st,mv))
  {
    mv.course2++;
    if (mv.course2 == in.Courses())
	    return false;
  }
  return true;
}

bool TT_SwapLecturesNeighborhoodExplorer::NextCourse2(const TT_State& st, SwapLectures& mv)  const
{
  do 
  {
    mv.course2++;
    if (mv.course2 == in.Courses())
	    return false;
  }
  while (mv.course2 == mv.course1 || st(mv.course2,mv.period1) != -1
	 || !in.Available(mv.course2,mv.period1) || !FirstPeriod2(st,mv));
  return true;
}

bool TT_SwapLecturesNeighborhoodExplorer::FirstPeriod1(const TT_State& st, SwapLectures& mv) const
{
  mv.lecture_index1 = 0;
  mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
  mv.room1 = st(mv.course1,mv.period1);
  while (!FirstCourse2(st,mv))
  {
    mv.lecture_index1++;
    if (mv.lecture_index1 == in.CourseVector(mv.course1).Lectures())
      return false;
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
    mv.room1 = st(mv.course1,mv.period1);      
  }
  return true;
}

bool TT_SwapLecturesNeighborhoodExplorer::NextPeriod1(const TT_State& st, SwapLectures& mv)  const
{
  do
  { 
    mv.lecture_index1++;
    if (mv.lecture_index1 == in.CourseVector(mv.course1).Lectures())
	    return false;
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
    mv.room1 = st(mv.course1,mv.period1);      
  }
  while (!FirstCourse2(st,mv));
  return true;
}

int SwapLecturesDeltaConflicts::ComputeDeltaCost(const TT_State& st, const SwapLectures& mv) const
{
  int cost = 0;

  cost -= st.CoursePeriodConflicts(mv.course1,mv.period1);  
  cost += st.CoursePeriodConflicts(mv.course1,mv.period2);  
  cost -= st.CoursePeriodConflicts(mv.course2,mv.period2);  
  cost += st.CoursePeriodConflicts(mv.course2,mv.period1);  

  if (in.Conflict(mv.course1,mv.course2))
    cost -= 2; // remove two "apparent" conflicts added above
  return cost;
}

int SwapLecturesDeltaRoomCapacity::ComputeDeltaCost(const TT_State& st, const SwapLectures& mv) const
{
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

int SwapLecturesDeltaMinWorkingDays::ComputeDeltaCost(const TT_State& st, 
						    const SwapLectures& mv) const
{
  int cost = 0;
  unsigned day1 = mv.period1 / in.PeriodsPerDay();
  unsigned day2 = mv.period2 / in.PeriodsPerDay();

  if (day1 == day2)
    return 0;
  if (st.WorkingDays(mv.course1) <= in.CourseVector(mv.course1).MinWorkingDays()
      && st.CourseDailyLectures(mv.course1,day1) == 1
      && st.CourseDailyLectures(mv.course1,day2) >= 1)
    cost++;
  else if (st.WorkingDays(mv.course1) < in.CourseVector(mv.course1).MinWorkingDays()
      && st.CourseDailyLectures(mv.course1,day1) > 1
      && st.CourseDailyLectures(mv.course1,day2) == 0)
    cost--;
  if (st.WorkingDays(mv.course2) <= in.CourseVector(mv.course2).MinWorkingDays()
      && st.CourseDailyLectures(mv.course2,day2) == 1
      && st.CourseDailyLectures(mv.course2,day1) >= 1)
    cost++;
  else if (st.WorkingDays(mv.course2) < in.CourseVector(mv.course2).MinWorkingDays()
      && st.CourseDailyLectures(mv.course2,day2) > 1
      && st.CourseDailyLectures(mv.course2,day1) == 0)
    cost--;
  return cost;
}

int SwapLecturesDeltaIsolatedLectures::ComputeDeltaCost(const TT_State& st, const SwapLectures& mv) const
{
  TT_State& st1 = const_cast<TT_State&>(st); // force constness of st
  unsigned a, g;
  int cost = 0;

  if (mv.period1 == mv.period2) return 0;

  for (a = 0; a < in.CourseCurricula(mv.course1); a++)
  {
    g = in.CourseCurriculum(mv.course1,a);
    if (in.CurriculumMember(mv.course2,g))
	     continue;
    cost += st.IsolatedLecturesRemoveCost(g,mv.period1);
    st1.DecCurriculumPeriodLectures(g,mv.period1);
    cost += st.IsolatedLecturesAddCost(g,mv.period2);
    st1.IncCurriculumPeriodLectures(g,mv.period1);
  }
  for (a = 0; a < in.CourseCurricula(mv.course2); a++)
  {
    g = in.CourseCurriculum(mv.course2,a);
    if (in.CurriculumMember(mv.course1,g))
	    continue;
    cost += st.IsolatedLecturesRemoveCost(g,mv.period2);
    st1.DecCurriculumPeriodLectures(g,mv.period2);
    cost += st.IsolatedLecturesAddCost(g,mv.period1);
    st1.IncCurriculumPeriodLectures(g,mv.period2);
  }
  return cost;
}

int SwapLecturesDeltaRoomStability::ComputeDeltaCost(const TT_State& st, const SwapLectures& mv) const
{ 
  int cost = 0;

  if (mv.room1 == mv.room2) return 0;
  if (st.CourseRoom(mv.course1,mv.room1) == 1)
    cost--;
  if (st.CourseRoom(mv.course1,mv.room2) == 0) 
    cost++;
  if (st.CourseRoom(mv.course2,mv.room2) == 1)
    cost--;
  if (st.CourseRoom(mv.course2,mv.room1) == 0) 
    cost++;
  return cost;
}

/*****************************************************************************
 * Kick Neighborhood Explorer Methods for main search
 *****************************************************************************/

bool operator==(const Kick& mv1, const Kick& mv2)
{
  return mv1.course1 == mv2.course1 
    && mv1.period1 == mv2.period1
    && mv1.room1 == mv2.room1
    && mv1.lecture_index1 == mv2.lecture_index1
    && mv1.course2 == mv2.course2 
    && mv1.period2 == mv2.period2
    && mv1.room2 == mv2.room2
    && mv1.lecture_index2 == mv2.lecture_index2   
    && mv1.period3 == mv2.period3
    && mv1.room3 == mv2.room3;
}

bool operator!=(const Kick& mv1, const Kick& mv2)
{
  return mv1.course1 != mv2.course1 
    || mv1.period1 != mv2.period1
    || mv1.room1 != mv2.room1
    || mv1.lecture_index1 != mv2.lecture_index1
    || mv1.course2 != mv2.course2 
    || mv1.period2 != mv2.period2
    || mv1.room2 != mv2.room2
    || mv1.lecture_index2 != mv2.lecture_index2
    || mv1.period3 != mv2.period3
    || mv1.room3 != mv2.room3;
}

bool operator<(const Kick& mv1, const Kick& mv2)
{
  return (mv1.course1 < mv2.course1)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 < mv2.period1)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 < mv2.lecture_index1)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 < mv2.course2)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 &&  mv1.period2 < mv2.period2)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 &&  mv1.period2 == mv2.period2 && mv1.lecture_index2 < mv2.lecture_index2)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 &&  mv1.period2 == mv2.period2 && mv1.lecture_index2 == mv2.lecture_index2 && mv1.period3 < mv2.period3)
    || (mv1.course1 == mv2.course1 &&  mv1.period1 == mv2.period1  && mv1.lecture_index1 == mv2.lecture_index1 && mv1.course2 == mv2.course2 &&  mv1.period2 == mv2.period2 && mv1.lecture_index2 == mv2.lecture_index2 && mv1.period3 == mv2.period3 && mv1.room3 < mv2.room3);
}
istream& operator>>(istream& is, Kick& mv)
{ 
  throw runtime_error("Operator >> for move Kick not implemented yet!");
  return is;
}

ostream& operator<<(ostream& os, const Kick& mv)
{
  if (mv.course2 != -1)
    return os << mv.course1 << ':' << mv.period1 << '|' <<  mv.room1 << "->" 
        	    << mv.course2 << ':' << mv.period2 << '|' <<  mv.room2 << "->"
              << mv.period3 << '|' << mv.room3;
  else 
    return os << mv.course1 << ':' << mv.period1 << '|' <<  mv.room1 << "->" 
         	    << mv.period2 << '|' <<  mv.room2;
}

TT_KickNeighborhoodExplorer::TT_KickNeighborhoodExplorer(const Faculty & pin, SolutionManager<Faculty,TT_State>& psm, 
  double mwd_bias, double cc_bias, 
#ifndef ENHANCED
  double rc_bias, double ar_bias, 
#endif
  double rs_bias, double s_bias)
  : NeighborhoodExplorer<Faculty,TT_State,Kick>(pin, psm, "TT_KickNeighborhoodExplorer") 
{
  min_working_days_bias = mwd_bias;
  critical_course_bias = cc_bias; 
#ifndef ENHANCED
  capacity_bias = rc_bias;
  adequate_room_bias = ar_bias;
#endif
  stability_bias = rs_bias;
  swap_bias = s_bias; 
}

void TT_KickNeighborhoodExplorer::RandomMove(const TT_State& st, Kick& mv) const 
{ 
  bool found;
  do 
  {
    RandomType(st,mv);
    RandomFirstLecture(st,mv);
    found = RandomTargetSlot(st,mv);
    if (found)
    {
       if (mv.course2 != -1)
         found = RandomKickPart(st,mv);
    }
  }
  while (!found);
}

void TT_KickNeighborhoodExplorer::RandomType(const TT_State& st, Kick& mv) const
{
  double random_double = Random::Uniform<double>(0.0,1.0);
  if (st.MinWorkingDaysViolations() > 0 && random_double < min_working_days_bias)
    mv.type = KickType::MIN_WORKING_DAYS;
  else if (random_double >= min_working_days_bias && random_double < min_working_days_bias + critical_course_bias)
    mv.type = KickType::CRITICAL_COURSE;
  else if (st.StabilityViolations() > 0 && random_double >= min_working_days_bias + critical_course_bias 
       && random_double < min_working_days_bias + critical_course_bias + stability_bias)
    mv.type = KickType::STABILITY;
#ifndef ENHANCED
  else if (st.CapacityViolations() > 0 && random_double >= min_working_days_bias + critical_course_bias + stability_bias
       && random_double < min_working_days_bias + critical_course_bias + stability_bias + capacity_bias)
    mv.type = KickType::CAPACITY;
#endif
  else
    mv.type = KickType::UNBIASED;

  mv.swap_move = (Random::Uniform<double>(0.0,1.0) < swap_bias);
#ifndef ENHANCED  
  mv.adequate_room_move = (Random::Uniform<double>(0.0,1.0) < adequate_room_bias);
#endif
}

void TT_KickNeighborhoodExplorer::RandomFirstLecture(const TT_State& st, Kick& mv) const
{
  unsigned i, lecture1;
  unsigned day;

  if (mv.type == KickType::MIN_WORKING_DAYS)
  { // select a biased move: a course with a violation and a move to a new day  
    i = Random::Uniform<unsigned>(0,st.MinWorkingDaysViolations()-1);
    mv.course1 = st.MinWorkingDaysViolation(i);     
    do
    {// search for a lecture in a day with 2+ lectures
      mv.lecture_index1 = Random::Uniform<unsigned>(0,in.CourseVector(mv.course1).Lectures()-1); 
      mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1); 
      day = mv.period1 / in.PeriodsPerDay();
    } 
    while (st.CourseDailyLectures(mv.course1, day) == 1); 
  }
  else if (mv.type == KickType::CRITICAL_COURSE)
  {
    i = Random::Uniform<unsigned>(0, in.CriticalLectures() - 1);
    lecture1 = in.CriticalLecture(i);
    mv.course1 = in.LectureCourse(lecture1);
    mv.lecture_index1 = in.LecturePosition(lecture1);
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
  }
#ifndef ENHANCED  
  else if (mv.type == KickType::CAPACITY)
  {
    i = Random::Uniform<unsigned>(0,st.CapacityViolations()-1);
    lecture1 = st.CapacityViolation(i);
    mv.course1 = in.LectureCourse(lecture1);
    mv.lecture_index1 = in.LecturePosition(lecture1);
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
  }
#endif
  else if (mv.type == KickType::STABILITY)
  {
    i = Random::Uniform<unsigned>(0,st.StabilityViolations()-1);
    mv.course1 = st.StabilityViolation(i);
    mv.lecture_index1 = Random::Uniform<unsigned>(0,in.CourseVector(mv.course1).Lectures()-1); 
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1); 
  }
  else  // mv.type == KickType::UNBIASED
  {
    lecture1 = Random::Uniform<unsigned>(0,in.TotalLectures()-1);
    mv.course1 = in.LectureCourse(lecture1);
    mv.lecture_index1 = in.LecturePosition(lecture1);
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
  }
  mv.room1 = st(mv.course1,mv.period1);
}

bool TT_KickNeighborhoodExplorer::RandomTargetSlot(const TT_State& st, Kick& mv) const
{// Draw a random new pair <period2,room2> (accept also period2 = period1)
  unsigned i, count = 0;
  unsigned day;
  const unsigned MAX_COUNT = 100; // TODO: rethink the magic number 100

  // Step 1: select mv.period2
  if (mv.type == KickType::MIN_WORKING_DAYS)
  { //in case of min_working_days_bias move, period2 should be toward a day without lectures 
     do 
     { 
       i = Random::Uniform<unsigned>(0,in.AvailablePeriods(mv.course1) - 1);
       mv.period2 = in.AvailablePeriod(mv.course1, i); 
       day = mv.period2 / in.PeriodsPerDay();
       count++;
       if (count == MAX_COUNT) return false;
     } // Avoid period2 with two or more conflicts. In case of one conflict, room2 MUST be selected
       // so as to remove the conflict (and period3 should be different from period2)
     while (st.CourseDailyLectures(mv.course1, day) > 0  // includes both st(mv.course1,mv.period2) != -1 and day1 == day2
            || st.CoursePeriodConflicts(mv.course1,mv.period2) > 1); 
  }
  else // mv.type == KickType::CAPACITY or mv.type == KickType::STABILITY or mv.type == KickType::UNBIASED or mv.type == KickType::CRITICAL_COURSE
  {
    do 
    { 
       i = Random::Uniform<unsigned>(0,in.AvailablePeriods(mv.course1) - 1);
       mv.period2 = in.AvailablePeriod(mv.course1, i); 
      count++;
      if (count == MAX_COUNT) return false;
    } // Avoid period2 with two or more conflicts. In case of one conflict, room2 MUST be selected
      // so as to remove the conflict (and period3 should be different from period2)
    while ((st(mv.course1,mv.period2) != -1 && mv.period2 != mv.period1) 
           || st.CoursePeriodConflicts(mv.course1,mv.period2) > 1); 
  }

  // Step 2: select course2 and room2
  if (mv.period2 != mv.period1)
  {
    if (st.CoursePeriodConflicts(mv.course1,mv.period2) == 1)
    { // select the room occupied by the conflicting lecture (independently from the bias, which is ignored (OK? FIXME?))
      mv.course2 = st.ConflictingCourse(mv.course1,mv.period2);
      mv.room2 = st(mv.course2, mv.period2);
    }
    else 
    {// select a random room 
#ifndef ENHANCED
      if (mv.type == KickType::CAPACITY)
      {
        i  = Random::Uniform<unsigned>(0,in.AdequateRooms(mv.course1)-1);
        mv.room2 = in.AdequateRoom(mv.course1, i); // select from the list of rooms big enough
      }
      else 
#endif
      if (mv.type == KickType::STABILITY)
      {
        do
        {
          mv.room2 = Random::Uniform<unsigned>(0,in.Rooms()-1); 
        } while (st.CourseRoom(mv.course1, mv.room2) + (mv.room1 != mv.room2) < 2);
      }
      else // mv.type == KickType::UNBIASED or KickType::MIN_WORKING_DAYS or mv.type == KickType::CRITICAL_COURSE
      {
#ifndef ENHANCED          
        if (mv.adequate_room_move)
        {
#endif
          i  = Random::Uniform<unsigned>(0,in.AdequateRooms(mv.course1)-1);
          mv.room2 = in.AdequateRoom(mv.course1, i); // select from the list of rooms big enough
#ifndef ENHANCED  
        }
        else
          mv.room2 = Random::Uniform<unsigned>(0,in.Rooms()-1);
#endif            
      }
      mv.course2 = st.RoomLecture(mv.room2, mv.period2);
    }
  }
  else // select a random room s.t. room2 != room1
  {
#ifndef ENHANCED
    if (mv.type == KickType::CAPACITY)
    { // in this case, room1 is surely not adequate
      i  = Random::Uniform<unsigned>(0,in.AdequateRooms(mv.course1)-1);
      mv.room2 = in.AdequateRoom(mv.course1, i); // select from the list of rooms big enough
    }
    else 
#endif
    if (mv.type == KickType::STABILITY)
    { // in this case, we ignore the adequate room bias
      do
      {
        mv.room2 = Random::Uniform<unsigned>(0,in.Rooms()-1); 
      } while (st.CourseRoom(mv.course1, mv.room2) < 1 || mv.room2 == mv.room1);
    }
    else // mv.type == KickType::UNBIASED or ...
    { 
#ifndef ENHANCED          
      if (mv.adequate_room_move)
      { // find, if it exists, an adequate, different room 
#endif
        if (in.AdequateRooms(mv.course1) == 1 && in.AdequateRoom(mv.course1,0) == mv.room1)
          return false; 
        do 
        {
           i  = Random::Uniform<unsigned>(0,in.AdequateRooms(mv.course1)-1);
           mv.room2 = in.AdequateRoom(mv.course1, i);
        }
        while (mv.room2 == mv.room1);
#ifndef ENHANCED        
      }        
      else
      {
        mv.room2 = Random::Uniform<unsigned>(0,in.Rooms()-2);
        if (mv.room2 >= mv.room1)
          mv.room2++;
      }
#endif
    }
    mv.course2 = st.RoomLecture(mv.room2, mv.period2);
  }
  return true;
}

bool TT_KickNeighborhoodExplorer::RandomKickPart(const TT_State& st, Kick& mv) const
{ // Create the second leg of the move (if mv.course2 == -1), otherwise the move is complete
  unsigned i, count = 0;
  const unsigned MAX_COUNT = 100;
  mv.lecture_index2 = st.CoursePeriodPosition(mv.course2, mv.period2);
  if (mv.swap_move
      && in.Available(mv.course2,mv.period1) 
      && (st(mv.course2,mv.period1) == -1 || mv.period1 == mv.period2)
      && !SwapCreatesConflict(st,mv))
  { // do a swap move 
    mv.period3 = mv.period1;
    mv.room3 = mv.room1;
  }
  else
  {
  do 
  {
    i = Random::Uniform<unsigned>(0,in.AvailablePeriods(mv.course2)-1);
    mv.period3 = in.AvailablePeriod(mv.course2,i);
#ifndef ENHANCED
    if (mv.adequate_room_move)
    {
#endif
      i = Random::Uniform<unsigned>(0,in.AdequateRooms(mv.course2)-1);
      mv.room3 = in.AdequateRoom(mv.course2, i); // select from the list of rooms big enough
#ifndef ENHANCED
    }
    else
      mv.room3 = Random::Uniform<unsigned>(0,in.Rooms()-1); 
#endif        
    count++;
    if (count == MAX_COUNT) return false;
  }
  while (st.RoomLecture(mv.room3,mv.period3) != -1 
          || KickCreatesConflict(st,mv));  
  }
  return true;
}

bool TT_KickNeighborhoodExplorer::KickCreatesConflict(const TT_State& st, const Kick& mv) const
{  
   // the second leg of the move creates a conflict in the following cases:
   // 1. It creates 2 or more conflicts
   // 2. It creates 1 conflict, and the conflict does not disappear with the first leg
   // 3. course2 already has a lecture in period 3 (with period2 != period3)
   // 4. course1 and course2 are in conflict and course2 is not moved (period2 = period3)
  return (st.CoursePeriodConflicts(mv.course2,mv.period3) > 1)
      || (st.CoursePeriodConflicts(mv.course2,mv.period3) == 1 
           && !(in.Conflict(mv.course1,mv.course2) && mv.period1 == mv.period3)) // (...) = the conflict goes away
      || (mv.period2 != mv.period3 && st(mv.course2,mv.period3) != -1)      
      || (in.Conflict(mv.course1,mv.course2) && mv.period2 == mv.period3);
} 

bool TT_KickNeighborhoodExplorer::SwapCreatesConflict(const TT_State& st, const Kick& mv) const
{  
   // the second leg (swap) of the move creates a conflict in the following cases:
   // 1. It creates 2 or more conflicts
   // 2. It creates 1 conflict, and the conflict does not disapper with the first leg
   return (st.CoursePeriodConflicts(mv.course2,mv.period1) > 1)
      || (st.CoursePeriodConflicts(mv.course2,mv.period1) == 1 && !(in.Conflict(mv.course1,mv.course2)));
} 

bool TT_KickNeighborhoodExplorer::FeasibleMove(const TT_State& st, const Kick& mv) const
{ //NOTE: not used by RandomMove (for efficiency), only by FirstMove/NextMove
  if (!in.Available(mv.course1,mv.period2) 
      || (mv.period1 != mv.period2 && st(mv.course1,mv.period2) != -1)
      || (st.CoursePeriodConflicts(mv.course1,mv.period2) > 1)
      || (st.CoursePeriodConflicts(mv.course1,mv.period2) == 1 
          && !(mv.course2 != -1 && in.Conflict(mv.course1,mv.course2) && mv.period2 != mv.period3)))
          //condition for the conflict to disappear
          return false;

  if (mv.course2 != -1)
  {
    if (mv.course1 == static_cast<unsigned>(mv.course2)
      || !in.Available(mv.course2,mv.period3)
      || (mv.period2 != mv.period3 && st(mv.course2,mv.period3) != -1)
      || (st.RoomLecture(mv.room3,mv.period3) != -1 || (mv.period3 == mv.period1 && mv.room3 == mv.room1))
      || (st.CoursePeriodConflicts(mv.course2,mv.period3) > 1)
      || (st.CoursePeriodConflicts(mv.course2,mv.period3) == 1 
           && !(in.Conflict(mv.course1,mv.course2) && mv.period1 == mv.period3))
      || (in.Conflict(mv.course1,mv.course2) && mv.period2 == mv.period3))
      return false;
  }
  return true; 
} 

void TT_KickNeighborhoodExplorer::MakeMove(TT_State& st, const Kick& mv) const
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

void TT_KickNeighborhoodExplorer::FirstMove(const TT_State& st, Kick& mv)  const
{ 
  mv.course1 = 0;
  mv.lecture_index1 = 0;
  mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
  mv.room1 = st(mv.course1,mv.period1);      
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
  while (!FeasibleMove(st,mv))
    AnyNextMove(st,mv);
  
}

bool TT_KickNeighborhoodExplorer::NextMove(const TT_State& st, Kick& mv) const 
{ 
  do
    if (!AnyNextMove(st,mv))
      return false;
  while (!FeasibleMove(st,mv));
  return true;
}

bool TT_KickNeighborhoodExplorer::AnyNextMove(const TT_State& st, Kick& mv) const 
{ 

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
  else if (mv.lecture_index1  < in.CourseVector(mv.course1).Lectures() - 1)
  {
    mv.lecture_index1++;
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
    mv.room1 = st(mv.course1,mv.period1);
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
	  mv.course1++;
    mv.lecture_index1 = 0;
    mv.period1 = st.LecturePeriod(mv.course1,mv.lecture_index1);
    mv.room1 = st(mv.course1,mv.period1);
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

int KickDeltaRoomCapacity::ComputeDeltaCost(const TT_State& st, const Kick& mv) const
{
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

int KickDeltaMinWorkingDays::ComputeDeltaCost(const TT_State& st, const Kick& mv) const
{
  int cost = 0;
  unsigned day1 = mv.period1 / in.PeriodsPerDay();
  unsigned day2 = mv.period2 / in.PeriodsPerDay();

  if (day1 != day2)
  {
    if (st.WorkingDays(mv.course1) <= in.CourseVector(mv.course1).MinWorkingDays()
     && st.CourseDailyLectures(mv.course1,day1) == 1
     && st.CourseDailyLectures(mv.course1,day2) >= 1)
      cost++;
    else if (st.WorkingDays(mv.course1) < in.CourseVector(mv.course1).MinWorkingDays()
      && st.CourseDailyLectures(mv.course1,day1) > 1
      && st.CourseDailyLectures(mv.course1,day2) == 0)
      cost--;
  }

  if (mv.course2 != -1)
  {  
    unsigned day3 = mv.period3 / in.PeriodsPerDay();
    if (day2 != day3)
    {
      if (st.WorkingDays(mv.course2) <= in.CourseVector(mv.course2).MinWorkingDays()
        && st.CourseDailyLectures(mv.course2,day2) == 1
        && st.CourseDailyLectures(mv.course2,day3) >= 1)
          cost++;
      else if (st.WorkingDays(mv.course2) < in.CourseVector(mv.course2).MinWorkingDays()
         && st.CourseDailyLectures(mv.course2,day2) > 1
         && st.CourseDailyLectures(mv.course2,day3) == 0)
           cost--;
    }
  }
  return cost;
}

int KickDeltaIsolatedLectures::ComputeDeltaCost(const TT_State& st, const Kick& mv) const
{
  TT_State& st1 = const_cast<TT_State&>(st); // force constness of st
  unsigned i, g;
  int cost = 0;

  // period1 == period2 and period2 == period3 are forbidden (no need to consider them here)
  if (mv.course2 == -1)
  {
    if (mv.period1 == mv.period2) return 0;
    for (i = 0; i < in.CourseCurricula(mv.course1); i++)
    {
      g = in.CourseCurriculum(mv.course1,i);
      cost += st.IsolatedLecturesRemoveCost(g,mv.period1);
      st1.DecCurriculumPeriodLectures(g,mv.period1);
      cost += st.IsolatedLecturesAddCost(g,mv.period2);
      st1.IncCurriculumPeriodLectures(g,mv.period1);
    }
  }
  else
  {
    for (i = 0; i < in.CourseCurricula(mv.course1); i++)
    { 
      g = in.CourseCurriculum(mv.course1,i);
      if (in.CurriculumMember(mv.course2,g))
      { // treat it as a single movement from mv.period1 to mv.period3
        cost += st.IsolatedLecturesRemoveCost(g,mv.period1);
        st1.DecCurriculumPeriodLectures(g,mv.period1);
        cost += st.IsolatedLecturesAddCost(g,mv.period3);
        st1.IncCurriculumPeriodLectures(g,mv.period1);
      }
      else
      {
        cost += st.IsolatedLecturesRemoveCost(g,mv.period1);
        st1.DecCurriculumPeriodLectures(g,mv.period1);
        cost += st.IsolatedLecturesAddCost(g,mv.period2);
        st1.IncCurriculumPeriodLectures(g,mv.period1);
      }
    }
    for (i = 0; i < in.CourseCurricula(mv.course2); i++)
      {
        g = in.CourseCurriculum(mv.course2,i);
        if (in.CurriculumMember(mv.course1,g))
	        continue; // already taken care of in the for-loop above
        cost += st.IsolatedLecturesRemoveCost(g,mv.period2);
        st1.DecCurriculumPeriodLectures(g,mv.period2);
        cost += st.IsolatedLecturesAddCost(g,mv.period3);
        st1.IncCurriculumPeriodLectures(g,mv.period2);
      }
  }
  return cost;
}

int KickDeltaRoomStability::ComputeDeltaCost(const TT_State& st, const Kick& mv) const
{ 
  int cost = 0;

  if (mv.room1 != mv.room2)
  {
    if (st.CourseRoom(mv.course1,mv.room1) == 1)
      cost--;
    if (st.CourseRoom(mv.course1,mv.room2) == 0) 
      cost++;
  }

  if (mv.course2 != -1 && mv.room2 != mv.room3)
  {
    if (st.CourseRoom(mv.course2,mv.room2) == 1)
      cost--;
    if (st.CourseRoom(mv.course2,mv.room3) == 0) 
      cost++;
  }
  return cost;
}

