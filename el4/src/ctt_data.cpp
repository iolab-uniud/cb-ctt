// File ctt_data.cpp -- EasyLocal 4 port of CTT_Data.cc (see ctt_data.hpp)
#include "ctt_data.hpp"
#include <stdexcept>

namespace ctt {

Course::Course(string n, string t, unsigned l, unsigned s, unsigned mwd) 
  : name(n), teacher(t)
{ 
  lectures = l;
  students = s;
  min_working_days = mwd;
} 

ostream& operator<<(ostream& os, const Course& c)
{
  os << c.name << " " << c.teacher << " " << c.lectures << " "
     << c.min_working_days << " " << c.students << " " << c.start_index;
  return os;
}

istream& operator>>(istream& is, Course& c)
{
  int buffer;
  is >> c.name >> c.teacher >> c.lectures >> c.min_working_days >> c.students >> buffer;
  // A course with more min_working_days than lectures is considered a data error that can be corrected 
  if (c.min_working_days > c.lectures)
    c.min_working_days = c.lectures;
  return is;
}

ostream& operator<<(ostream& os, const Curriculum& g)
{
  os << g.Name() << " " << g.Size();
  return os;
}

ostream& operator<<(ostream& os, const Room& r)
{
  return os << r.name << " " << r.capacity;
}

istream& operator>>(istream& is, Room& r)
{
  int buffer;
  is >> r.name >> r.capacity >> buffer;
  return is;
}

Faculty Faculty::read(istream& is)
{
  Faculty f;
  f.Load(is);
  return f;
}

void Faculty::Load(istream& is)
{
  string course_name;
  unsigned curriculum_size, days, unavail_constraints;
  unsigned i, c, c1, c2, r, cu, p, l, period_index, day_index;
  int index;
  string buffer;
    
  if (!is)
    throw runtime_error("Cannot read the instance");
  
  is >> buffer >> name;
  is >> buffer >> courses;
  is >> buffer >> rooms;
  is >> buffer >> days;
  is >> buffer >> periods_per_day;
  is >> buffer >> curricula;
  is >> buffer >> buffer >> buffer; // reads info not used for this formulation (present in the ectt format)
  is >> buffer >> unavail_constraints;
  is >> buffer >> buffer;

  total_lectures = 0;
  periods = days * periods_per_day;
  
  // Allocate vectors and matrices
  course_vect.resize(courses);
  room_vect.resize(rooms); 
  curricula_vect.resize(curricula);
  
  availability.resize(courses, vector<bool>(periods,true));
  available_periods.resize(courses, vector<unsigned>(periods));
  adequate_rooms.resize(courses, vector<unsigned>(rooms));
  conflict.resize(courses, vector<bool>(courses, false));
  conflict_list.resize(courses);
  curricula_list.resize(courses);
  course_curriculum_membership.resize(courses, vector<bool>(curricula,false));
  for (c = 0; c < courses; c++)
  {
    iota(available_periods[c].begin(), available_periods[c].end(), 0);
    iota(adequate_rooms[c].begin(), adequate_rooms[c].end(), 0);
  }  
  // Read courses
  is >> buffer;
  for (c = 0; c < courses; c++)
    {
      is >> course_vect[c];
      course_vect[c].SetStartIndex(total_lectures);
      total_lectures += course_vect[c].Lectures();
      for (l = 0; l < course_vect[c].Lectures(); l++)
        lecture_position.push_back(make_pair(c,l));
    }
  
  // Read rooms
  is >> buffer;
  for (r = 0; r < rooms; r++)
    is >> room_vect[r];
  
  // Read curricula
  is >> buffer;
  for (cu = 0; cu < curricula; cu++)
    {
      is >> buffer >> curriculum_size;
      curricula_vect[cu].SetName(buffer);
      unsigned i1, i2;
      for (i1 = 0; i1 < curriculum_size; i1++)
        {
          is >> course_name;
          index = CourseIndex(course_name);
          if (index == -1)
            throw invalid_argument("Course " + course_name + " does not exist");
          c1 = static_cast<unsigned>(index);          
          curricula_vect[cu].AddMember(c1);
          course_curriculum_membership[c1][cu] = true;
          curricula_list[c1].push_back(cu);
          for (i2 = 0; i2 < i1; i2++)
            {
              c2 = curricula_vect[cu][i2];
              AddConflict(c1,c2);
            }
        } 
    }
  
  // Read constraints
  is >> buffer;
  for (i = 0; i < unavail_constraints; i++)
    {
      is >> course_name  >> day_index >> period_index;
      p = day_index * periods_per_day +  period_index;
      index = CourseIndex(course_name);
      if (index == -1)
        throw invalid_argument("Course " + course_name + " does not exist");
      c = static_cast<unsigned>(index); 
      availability[c][p] = false;
      RemoveElement(available_periods[c], p);
    }
  
  // the last part of the file is ignored in this formulation      
  is >> buffer;

  // Add same-teacher constraints
  for (c1 = 0; c1 < courses - 1; c1++)
    for (c2 = c1+1; c2 < courses; c2++)
      if (course_vect[c1].Teacher() == course_vect[c2].Teacher())
        AddConflict(c1,c2);

  // NOTE (EL4 port): critical courses/lectures are computed by the Kick explorer

  // Identify adequate rooms
  for (c = 0; c < courses; c++)
  {
    for (r = 0; r < rooms; r++)
      if (course_vect[c].Students() > room_vect[r].Capacity())
        RemoveElement(adequate_rooms[c], r);
    // NOTE: an instance with a course with no adequete rooms is considered ill-defined
    // this is questionable and could be remove, by setting all rooms as adequate in this case    
    if (adequate_rooms[c].size() == 0)
      throw invalid_argument("Course " + to_string(c) + " has no adequate rooms");
  }
}

void Faculty::AddConflict(unsigned c1, unsigned c2)
{
  if (!conflict[c1][c2])
    {
      conflict[c1][c2] = true;
      conflict[c2][c1] = true;  
      conflict_list[c1].push_back(c2);
      conflict_list[c2].push_back(c1);
    }
}      

ostream& operator<<(ostream& os, const Faculty& f)
{
  unsigned i, j;
  os << f.name << endl;
  os << "Courses : " << f.courses << endl;
  os << "Lectures: " << f.total_lectures << endl;
  os << "Rooms : " << f.rooms << endl;
  os << "Periods : " << f.periods << " (" 
     << f.periods_per_day << " per day)" << endl;
  os << endl;
  
  os << "Courses: " << endl;
  for (i = 0; i < f.course_vect.size(); i++)
    os << f.course_vect[i] << endl;
  os << endl;
  os << "Rooms: " << endl;
  for (i = 0; i < f.room_vect.size(); i++)
    os << f.room_vect[i] << endl;
  os << endl;
  os << "Curricula: " << endl;
  for (i = 0; i < f.curricula; i++)
    {
      os << f.curricula_vect[i].Name() << " :  ";
      for (j = 0; j < f.curricula_vect[i].Size(); j++)
        os << f.course_vect[f.curricula_vect[i][j]].Name() << " ";
      os << endl;
    }
  os << endl;
  os << "Curricula memberships: " << endl;
  for (i = 0; i < f.courses; i++)
    {
      os << i << " : ";
      for (unsigned j = 0; j < f.CourseCurricula(i); j++)
        os << f.CourseCurriculum(i,j) << " ";
      os << endl;
    }
  os << endl;
  os << "Conflicts: " << endl;
  for (i = 0; i < f.conflict.size(); i++)
    {
      for (j = 0; j < f.conflict[i].size(); j++)
        if (f.conflict[i][j])
          os << "X ";
        else 
          os << "- ";
      os << endl;
    }
  os << endl;
  os << "Conflict lists: " << endl;
  for (i = 0; i < f.courses; i++)
    {
      os << i << " : ";
      for (j = 0; j < f.CourseConflicts(i); j++)
        os << f.CourseConflict(i,j) << " ";
      os << endl;
    }
  os << endl;
  os << "Course <--> Period Availability: " << endl;
  for (i = 0; i < f.availability.size(); i++)
    {
      for (j = 0; j < f.availability[i].size(); j++)
        {
          if (f.availability[i][j])
            os << "- ";
          else
            os << "X ";
        }
      os << endl;
    }
  os << endl;

  os << "Course available periods: " << endl;
  for (i = 0; i < f.courses; i++)
    {
      for (j = 0; j < f.available_periods[i].size(); j++)
        {
          os << f.available_periods[i][j] << ' ';
        }
      os << endl;
    }
  os << endl;

  os << "Course adequate rooms: " << endl;
  for (i = 0; i < f.courses; i++)
    {
      for (j = 0; j < f.adequate_rooms[i].size(); j++)
        {
          os << f.adequate_rooms[i][j] << ' ';
        }
      os << endl;
    }
  os << endl;

  return os;
}

int Faculty::CourseIndex(string name) const
{
  for (unsigned i = 0; i < course_vect.size(); i++)
    if (course_vect[i].Name() == name)
      return i;
  return -1;
}

int Faculty::CurriculumIndex(string name) const
{
  for (unsigned i = 0; i < curricula_vect.size(); i++)
    if (curricula_vect[i].Name() == name)
      return i;
  return -1;    
}

int Faculty::RoomIndex(string name) const
{
  for (unsigned i = 0; i < room_vect.size(); i++)
    if (room_vect[i].Name() == name)
      return i;
  return -1;
}

TT_State::TT_State(const Faculty &f) 
  : in(&f),  timetable(in->Courses(), vector<int>(in->Periods(),-1)),
    room_lecture(in->Rooms(), vector<int>(in->Periods(), -1)), 
    curriculum_period_lectures(in->Curricula(), vector<unsigned>(in->Periods())),
    course_daily_lectures(in->Courses(), vector<unsigned>(in->Days())), 
    working_days(in->Courses()), lecture_room(in->Courses()), lecture_period(in->Courses()),
    course_period_conflicts(in->Courses(), vector<unsigned>(in->Periods(), 0)),
    course_rooms(in->Courses(), vector<unsigned>(in->Rooms(), 0)),
    used_rooms(in->Courses(), 0)
{
  for (unsigned c = 0; c < in->Courses(); c++)
    {
      lecture_room[c].resize(in->CourseVector(c).Lectures());
      lecture_period[c].resize(in->CourseVector(c).Lectures());
    }
}

bool operator==(const TT_State& st1, const TT_State& st2)
{
  return st1.timetable == st2.timetable;
}

unsigned TT_State::CoursePeriodPosition(unsigned c, unsigned p) const 
{ for (unsigned i = 0; i < in->CourseVector(c).Lectures(); i++) 
    if (lecture_period[c][i] == p) 
      return i; 
  return 0;
}

unsigned TT_State::ConflictingCourse(unsigned c, unsigned p) const
{ // find one course in conflict with course c in period p
  unsigned i, c2; 
  for (i = 0; i < in->CourseConflicts(c); i++)
  {
    c2 = in->CourseConflict(c,i);
    if (timetable[c2][p] != -1)
      return c2;
  }
  return 0;
}


void TT_State::ResetState()
{
  unsigned c, p, r, d, g;
  for (c = 0; c < in->Courses(); c++)
    for (p = 0; p < in->Periods(); p++)
    {
      timetable[c][p] = -1;
      course_period_conflicts[c][p] = 0;
    }

  for (r = 0; r < in->Rooms(); r++)
    for (p = 0; p < in->Periods(); p++)
      room_lecture[r][p] = -1;

  for (g = 0; g < in->Curricula(); g++)
    for (p = 0; p < in->Periods(); p++)
      curriculum_period_lectures[g][p] = 0;

  for (c = 0; c < in->Courses(); c++)
    {
      working_days[c] = 0;
      for (d = 0; d < in->Days(); d++)
        course_daily_lectures[c][d] = 0;
    }

  min_working_days_violation_list.clear();  
  capacity_violation_list.clear();  

  for (c = 0; c < in->Courses(); c++)
  {
    for (r = 0; r < in->Rooms(); r++)
      course_rooms[c][r] = 0;
    used_rooms[c] = 0;
  }
  stability_violation_list.clear();  
}

void TT_State::UpdateRedundantStateData() 
{
  unsigned p, c, c2, d, i, g, l, tl, r;
  int room;

  for (r = 0; r < in->Rooms(); r++)
    for (p = 0; p < in->Periods(); p++)
       room_lecture[r][p] = -1;
  for (c = 0; c < in->Courses(); c++)
    {
      for (p = 0; p < in->Periods(); p++)
        {
          room = timetable[c][p];
          if (room != -1)
            room_lecture[room][p] = c;
        }
    }

  for (c = 0; c < in->Courses(); c++)
    {
      for (g = 0; g < in->Curricula(); g++)
        if (in->CurriculumMember(c,g))
          for (p = 0; p < in->Periods(); p++)
            if (timetable[c][p] != -1)
              curriculum_period_lectures[g][p]++;
    }

  for (c = 0; c < in->Courses(); c++)
    {
      for (d = 0; d < in->Days(); d++)
        {
          for (p = d * in->PeriodsPerDay(); 
               p < (d+1) * in->PeriodsPerDay(); p++)
            {
              if (timetable[c][p] != -1)
                course_daily_lectures[c][d]++;
            }
          if (course_daily_lectures[c][d] >= 1)
            working_days[c]++;
        }
      if (InsufficientWorkingDays(c))
        min_working_days_violation_list.push_back(c);  
    }
 
  for (c = 0; c < in->Courses(); c++)
    {
      l = 0;
      for (p = 0; p < in->Periods(); p++)
        {
          if (timetable[c][p] != -1)
            {
              lecture_room[c][l] = timetable[c][p];
              lecture_period[c][l] = p;
              l++;
            }
        }
    }

  for (c = 0; c < in->Courses(); c++)
  {
    for (i = 0; i < in->CourseConflicts(c); i++)
      {
        c2 = in->CourseConflict(c,i);
        for (l = 0; l < in->CourseVector(c2).Lectures(); l++)
        {
          p = lecture_period[c2][l];
          course_period_conflicts[c][p]++;
        }
      }
  }

  for (tl = 0; tl < in->TotalLectures(); tl++)
  {
    c = in->LectureCourse(tl);
    l = in->LecturePosition(tl); 
    r = lecture_room[c][l];
    if (in->RoomVector(r).Capacity() < in->CourseVector(c).Students())
    {
       capacity_violation_list.push_back(tl);
    }
    course_rooms[c][r]++;
    if (course_rooms[c][r] == 1)
    {  
      used_rooms[c]++;
      if (used_rooms[c] == 2)
        stability_violation_list.push_back(c);
    }
  }
} 

int TT_State::IsolatedLecturesRemoveCost(unsigned g, unsigned p) const
{
  int cost = 0;
  const unsigned ppd = in->PeriodsPerDay();

  if (p % ppd == 0)
    { 
      if (curriculum_period_lectures[g][p+1] == 0)
        cost -= 1;
      else if (  ( curriculum_period_lectures[g][p+1] != 0)
                 && (curriculum_period_lectures[g][p+2] == 0)
                 && curriculum_period_lectures[g][p] == 1)
        {
          cost += curriculum_period_lectures[g][p+1];
        }          
    }
  else if (p % ppd == ppd-1)
    {
      if (curriculum_period_lectures[g][p-1] == 0)
        cost -= 1;
      else if ((curriculum_period_lectures[g][p-1] != 0)
               && (curriculum_period_lectures[g][p-2] == 0)
               && curriculum_period_lectures[g][p] == 1)
        {
          cost += curriculum_period_lectures[g][p-1];
        }
    }
  else 
    {
      if (curriculum_period_lectures[g][p+1] == 0 && curriculum_period_lectures[g][p-1] == 0)
        cost -= 1;
      else 
        {
          if ((curriculum_period_lectures[g][p+1] != 0)
              && ((((p+1) % ppd != ppd-1) && (curriculum_period_lectures[g][p+2] == 0))
                  || ((p+1) % ppd == ppd-1))
              && curriculum_period_lectures[g][p] == 1)
            cost += curriculum_period_lectures[g][p+1];
          if ((curriculum_period_lectures[g][p-1] != 0)
              && ((((p-1) % ppd != 0) && (curriculum_period_lectures[g][p-2] == 0))
                  || ((p - 1) % ppd == 0))
              && curriculum_period_lectures[g][p] == 1)
            cost += curriculum_period_lectures[g][p-1];
        }
    }
  return cost;
}

int TT_State::IsolatedLecturesAddCost(unsigned g, unsigned p) const
{
  int cost = 0;
  const unsigned ppd = in->PeriodsPerDay();
  if (p % ppd == 0)
    {
      if (curriculum_period_lectures[g][p+1] == 0)
        cost += 1;
      else if (curriculum_period_lectures[g][p+1] != 0 
               && curriculum_period_lectures[g][p+2] == 0 
               && curriculum_period_lectures[g][p] == 0) // remind the simulation
        cost -= curriculum_period_lectures[g][p+1];
    }
  else if (p % ppd == ppd-1)          
    {
      if (curriculum_period_lectures[g][p-1] == 0)
        cost += 1;
      else if (curriculum_period_lectures[g][p-1] != 0 
               && curriculum_period_lectures[g][p-2] == 0
               && curriculum_period_lectures[g][p] == 0)
        cost -= curriculum_period_lectures[g][p-1];
    }
  else 
    {
      if (curriculum_period_lectures[g][p+1] == 0 && curriculum_period_lectures[g][p-1] == 0)
        cost += 1;
      else 
        {
          if (curriculum_period_lectures[g][p+1] != 0 
              && ((((p+1) % ppd != ppd-1) && (curriculum_period_lectures[g][p+2] == 0))
                  || ((p+1) % ppd == ppd-1))
              && curriculum_period_lectures[g][p] == 0)
            cost -= curriculum_period_lectures[g][p+1];
          if (curriculum_period_lectures[g][p-1] != 0 
              && ((((p-1) % ppd != 0) && curriculum_period_lectures[g][p-2] == 0)
                  || ((p-1) % ppd == 0))
              && curriculum_period_lectures[g][p] == 0)
            cost -= curriculum_period_lectures[g][p-1] ;
        }
    }
  return cost;
}

ostream& operator<<(ostream& os, const TT_State& tt)
{
  unsigned i, j;
  int r;
  string course_name, room_name;
  
  for (i = 0; i < tt.timetable.size(); i++)
  {
    for (j = 0; j < tt.timetable[i].size(); j++)
    {
      r = tt.timetable[i][j];
      if (r != -1)
        os << tt.in->CourseVector(i).Name() << ' ' << tt.in->RoomVector(r).Name() << ' ' 
           << j / tt.in->PeriodsPerDay() << ' ' << j % tt.in->PeriodsPerDay() << endl;
    }
  }
  return os; 
}

istream& operator>>(istream& is, TT_State& st)
{ 
  unsigned c, l, day, period;
  int room;
  string course_name, room_name;

  st.ResetState();
  for (c = 0; c < st.in->Courses(); c++)
  {
    for (l = 0; l < st.in->CourseVector(c).Lectures(); l++)
    {
      is >> course_name >> room_name >> day >> period;          
      if (course_name != st.in->CourseVector(c).Name())
		    throw invalid_argument("Solution inconsistent with instance");
      room = st.in->RoomIndex(room_name);
      st.timetable[c][day * st.in->PeriodsPerDay() + period] = room;
    }
  }
  st.UpdateRedundantStateData();
  return is; 
}

void TT_State::Dump(ostream& os) const
{
  unsigned i, j;
  os << "TT_State: " << endl;
  for (i = 0; i < timetable.size(); i++)
    {
      for (j = 0; j < timetable[i].size(); j++)        
        os << setw(3) << timetable[i][j];
      os << endl;
    }
  os << endl;

  os << "Curriculum period lectures (redundant) " << endl;
  for (i = 0; i < curriculum_period_lectures.size(); i++)
    {
      for (j = 0; j < curriculum_period_lectures[i].size(); j++)        
        os << curriculum_period_lectures[i][j] << ' ';
      os << endl;
    }

  os << "Course daily lectures (redundant) " << endl;
  for (i = 0; i < course_daily_lectures.size(); i++)
    {
      for (j = 0; j < course_daily_lectures[i].size(); j++)        
        os << course_daily_lectures[i][j];
      os << endl;
    }
  os << endl;

  os << "Room lecture (redundant) " << endl;
  for (i = 0; i < room_lecture.size(); i++)
    {
      for (j = 0; j < room_lecture[i].size(); j++)        
        os << room_lecture[i][j] << ' ';
      os << endl;
    }
  os << endl;

  os << "Working days (redundant) " << endl;
  for (i = 0; i < working_days.size(); i++)
    os << working_days[i] << '/' << in->CourseVector(i).MinWorkingDays() << ' ';
  os << endl << endl;

  os << "List of courses violating min_working_days_constraint (redundant) " << endl;
  for (i = 0; i < min_working_days_violation_list.size(); i++)
    os << min_working_days_violation_list[i] << " ";
  os << endl << endl;

  os << "List of lectures violating capacity_constraint (redundant) " << endl;
  for (i = 0; i < capacity_violation_list.size(); i++)
    os << capacity_violation_list[i] << " ";
  os << endl << endl;

  os << "Course rooms (redundant) " << endl;
  for (i = 0; i < lecture_room.size(); i++)
    {
      for (j = 0; j < lecture_room[i].size(); j++)        
        os << lecture_room[i][j] << ' ';
      os << endl;
    }
  os << endl;

  os << "Course periods (redundant) " << endl;
  for (i = 0; i < lecture_period.size(); i++)
    {
      for (j = 0; j < lecture_period[i].size(); j++)        
        os << lecture_period[i][j] << ' ';
      os << endl;
    }
  os << endl;

  os << "Course period conflicts (redundant) " << endl;
  for (i = 0; i < course_period_conflicts.size(); i++)
    {
      for (j = 0; j < course_period_conflicts[i].size(); j++)        
        os << course_period_conflicts[i][j] << ' ';
      os << endl;
    }

  os << "Course rooms (redundant) " << endl;
  for (i = 0; i < course_rooms.size(); i++)
    {
      for (j = 0; j < course_rooms[i].size(); j++)        
        os << course_rooms[i][j] << " ";
      os << "(" << used_rooms[i] << ")" << endl;
    }
  os << "List of courses violating stability_constraint (redundant) " << endl;
  for (i = 0; i < stability_violation_list.size(); i++)
    os << stability_violation_list[i] << " ";
  os << endl << endl;
}

void TT_State::MoveLecture(unsigned course, unsigned lecture, unsigned from, unsigned to, unsigned old_room, unsigned new_room)
{
  unsigned from_day = from / in->PeriodsPerDay();
  unsigned to_day = to / in->PeriodsPerDay();
  unsigned a, g, i, c, tl;
  unsigned old_used_rooms;

  timetable[course][from] = -1;
  timetable[course][to] = new_room;

  room_lecture[old_room][from] = -1;
  room_lecture[new_room][to] = course;

  for (a = 0; a < in->CourseCurricula(course); a++)
    {
      g = in->CourseCurriculum(course,a);
      curriculum_period_lectures[g][from]--;
      curriculum_period_lectures[g][to]++;
    } 

  if (from_day != to_day)
  {
    UpdateWorkingDayData(course, from_day, to_day);
  }
  lecture_room[course][lecture] = new_room;
  lecture_period[course][lecture] = to;

  for (i = 0; i < in->CourseConflicts(course); i++)
  {
    c = in->CourseConflict(course,i);
    course_period_conflicts[c][from]--;
    course_period_conflicts[c][to]++;
  }

  tl = in->CourseVector(course).StartIndex() + lecture;
  if (in->CourseVector(course).Students() > in->RoomVector(old_room).Capacity())
  {
    if (in->CourseVector(course).Students() <= in->RoomVector(new_room).Capacity())
      RemoveElement(capacity_violation_list, tl);
  }
  else if (in->CourseVector(course).Students() > in->RoomVector(new_room).Capacity())
    capacity_violation_list.push_back(tl);

  if (old_room != new_room)
  {
    old_used_rooms = used_rooms[course];
    course_rooms[course][old_room]--;
    if (course_rooms[course][old_room] == 0)
      used_rooms[course]--;
    course_rooms[course][new_room]++;
    if (course_rooms[course][new_room] == 1)
      used_rooms[course]++;
    if (old_used_rooms == 1 && used_rooms[course] == 2)
      stability_violation_list.push_back(course);
    else if (old_used_rooms == 2 && used_rooms[course] == 1)
      RemoveElement(stability_violation_list, course);
  }
}

void TT_State::SwapLectures(unsigned course1, unsigned lecture_index1, unsigned period1, unsigned room1, 
                  unsigned course2, unsigned lecture_index2, unsigned period2, unsigned room2)
{
  unsigned i, c, tl1, tl2;

  timetable[course1][period1] = -1;
  timetable[course2][period2] = -1;
  timetable[course1][period2] = room2;
  timetable[course2][period1] = room1;
  room_lecture[room1][period1] = course2;
  room_lecture[room2][period2] = course1;

  // update the redundant data
  unsigned day1 = period1 / in->PeriodsPerDay();
  unsigned day2 = period2 / in->PeriodsPerDay();
  unsigned a, g;
  unsigned old_used_rooms;

  // RoomLectures remain unchanged
  for (a = 0; a < in->CourseCurricula(course1); a++)
    {
      g = in->CourseCurriculum(course1,a);
      curriculum_period_lectures[g][period1]--;
      curriculum_period_lectures[g][period2]++;
    } 
  for (a = 0; a < in->CourseCurricula(course2); a++)
    {
      g = in->CourseCurriculum(course2,a);
      curriculum_period_lectures[g][period2]--;
      curriculum_period_lectures[g][period1]++;
    } 

  if (day1 != day2)
    {
      UpdateWorkingDayData(course1, day1, day2);
      UpdateWorkingDayData(course2, day2, day1);
    }

  lecture_room[course1][lecture_index1] = room2;
  lecture_period[course1][lecture_index1] = period2;	  
  lecture_room[course2][lecture_index2] = room1;
  lecture_period[course2][lecture_index2] = period1;	  


  for (i = 0; i < in->CourseConflicts(course1); i++)
  {
    c = in->CourseConflict(course1,i);
    course_period_conflicts[c][period1]--;
    course_period_conflicts[c][period2]++;
  }
  for (i = 0; i < in->CourseConflicts(course2); i++)
  {
    c = in->CourseConflict(course2,i);
    course_period_conflicts[c][period2]--;
    course_period_conflicts[c][period1]++;
  }

  tl1 = in->CourseVector(course1).StartIndex() + lecture_index1;
  if (in->CourseVector(course1).Students() > in->RoomVector(room1).Capacity())
  {
    if (in->CourseVector(course1).Students() <= in->RoomVector(room2).Capacity())
      RemoveElement(capacity_violation_list, tl1);
  }
  else if (in->CourseVector(course1).Students() > in->RoomVector(room2).Capacity())
    capacity_violation_list.push_back(tl1);

  tl2 = in->CourseVector(course2).StartIndex() + lecture_index2;
  if (in->CourseVector(course2).Students() > in->RoomVector(room2).Capacity())
  {
    if (in->CourseVector(course2).Students() <= in->RoomVector(room1).Capacity())
      RemoveElement(capacity_violation_list, tl2);
  }
  else if (in->CourseVector(course2).Students() > in->RoomVector(room1).Capacity())
    capacity_violation_list.push_back(tl2);

  if (room1 != room2)
  {
    old_used_rooms = used_rooms[course1];
    course_rooms[course1][room1]--;
    if (course_rooms[course1][room1] == 0)
      used_rooms[course1]--;
    course_rooms[course1][room2]++;
    if (course_rooms[course1][room2] == 1)
      used_rooms[course1]++;
    if (old_used_rooms == 1 && used_rooms[course1] == 2)
      stability_violation_list.push_back(course1);
    else if (old_used_rooms == 2 && used_rooms[course1] == 1)
      RemoveElement(stability_violation_list, course1);

    old_used_rooms = used_rooms[course2];
    course_rooms[course2][room2]--;
    if (course_rooms[course2][room2] == 0)
      used_rooms[course2]--;
    course_rooms[course2][room1]++;
    if (course_rooms[course2][room1] == 1)
      used_rooms[course2]++;
    if (old_used_rooms == 1 && used_rooms[course2] == 2)
      stability_violation_list.push_back(course2);
    else if (old_used_rooms == 2 && used_rooms[course2] == 1)
      RemoveElement(stability_violation_list, course2);
  }  
}

void TT_State::UpdateWorkingDayData(unsigned course, unsigned from_day, unsigned to_day)
{
  course_daily_lectures[course][from_day]--;
  course_daily_lectures[course][to_day]++;
  if (course_daily_lectures[course][from_day] == 0)
  { 
    if (course_daily_lectures[course][to_day] > 1)
    { // moving the lecture from a day with only that lecture to a day with already others lectures
      if (working_days[course] == in->CourseVector(course).MinWorkingDays())
        min_working_days_violation_list.push_back(course);
      working_days[course]--;
    }
    // else: no action (single lecture in both days)
  }
  else if (course_daily_lectures[course][to_day] == 1)
  {// moving the lecture from a day with other lectures to a day with no lectures
    working_days[course]++;  
    if (working_days[course] == in->CourseVector(course).MinWorkingDays())
    {
      RemoveElement(min_working_days_violation_list, course);
    }
  }
}

bool TT_State::CheckRedundantData(string* why) const
{
  auto fail = [why](const string& w) { if (why) *why = w; return false; };
  unsigned c, p, l, r;
  if (timetable.size() != in->Courses()) return fail("timetable rows");
  // well-formedness: lecture counts, availability, room occupation
  vector<vector<unsigned>> occupation(in->Rooms(), vector<unsigned>(in->Periods(), 0));
  for (c = 0; c < in->Courses(); c++)
  {
    unsigned count = 0;
    for (p = 0; p < in->Periods(); p++)
      if (timetable[c][p] != -1)
      {
        if (timetable[c][p] < 0 || static_cast<unsigned>(timetable[c][p]) >= in->Rooms()) return fail("room index");
        if (!in->Available(c,p)) return fail("unavailable period");
        occupation[timetable[c][p]][p]++;
        count++;
      }
    if (count != in->CourseVector(c).Lectures()) return fail("number of lectures of course " + to_string(c));
  }
  for (r = 0; r < in->Rooms(); r++)
    for (p = 0; p < in->Periods(); p++)
      if (occupation[r][p] > 1) return fail("room occupation");
  // lecture_period/lecture_room: a permutation of the lectures of the timetable
  for (c = 0; c < in->Courses(); c++)
    for (l = 0; l < in->CourseVector(c).Lectures(); l++)
      if (timetable[c][lecture_period[c][l]] != static_cast<int>(lecture_room[c][l])) return fail("lecture_period/lecture_room");
  for (c = 0; c < in->Courses(); c++)
  {
    vector<unsigned> ps(lecture_period[c]);
    sort(ps.begin(), ps.end());
    if (adjacent_find(ps.begin(), ps.end()) != ps.end()) return fail("duplicated lecture period");
  }
  // recompute the redundant data from the timetable
  TT_State fresh(*in);
  fresh.timetable = timetable;
  fresh.UpdateRedundantStateData();
  if (room_lecture != fresh.room_lecture) return fail("room_lecture");
  if (curriculum_period_lectures != fresh.curriculum_period_lectures) return fail("curriculum_period_lectures");
  if (course_daily_lectures != fresh.course_daily_lectures) return fail("course_daily_lectures");
  if (working_days != fresh.working_days) return fail("working_days");
  if (course_period_conflicts != fresh.course_period_conflicts) return fail("course_period_conflicts");
  if (course_rooms != fresh.course_rooms) return fail("course_rooms");
  if (used_rooms != fresh.used_rooms) return fail("used_rooms");
  auto sorted = [](vector<unsigned> v) { sort(v.begin(), v.end()); return v; };
  if (sorted(min_working_days_violation_list) != sorted(fresh.min_working_days_violation_list)) return fail("min_working_days_violation_list");
  if (sorted(stability_violation_list) != sorted(fresh.stability_violation_list)) return fail("stability_violation_list");
  // capacity_violation_list holds lecture indices, which depend on the lecture numbering:
  // check that it lists exactly the lectures in a room too small
  vector<unsigned> expected;
  for (c = 0; c < in->Courses(); c++)
    for (l = 0; l < in->CourseVector(c).Lectures(); l++)
      if (in->RoomVector(lecture_room[c][l]).Capacity() < in->CourseVector(c).Students())
        expected.push_back(in->CourseVector(c).StartIndex() + l);
  if (sorted(capacity_violation_list) != expected) return fail("capacity_violation_list");
  return true;
}

} // namespace ctt
