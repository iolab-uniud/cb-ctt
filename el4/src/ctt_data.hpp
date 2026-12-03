// File ctt_data.hpp -- EasyLocal 4 port of CTT_Data.hh (iolab-uniud/cb-ctt).
// Changes w.r.t. the original are limited to what EasyLocal 4 requires:
//  - Faculty is read from a stream (Faculty::read) instead of a file name;
//  - the cost weights are compile-time constants (as in CTT_Main.cc: {5,2,1});
//  - the critical courses/lectures (which depend on a run-time parameter)
//    are computed by the Kick explorer (see ctt_kick.hpp);
//  - TT_State keeps a pointer to the Faculty instead of a reference, so that
//    it is copy-assignable as EasyLocal 4 requires.
#ifndef CTT_DATA_HPP
#define CTT_DATA_HPP
#include <iostream>
#include <iomanip>
#include <vector>
#include <numeric>
#include <algorithm>
#include <string>
#include <utility>

namespace ctt {
using namespace std;

class Course
{
  friend ostream& operator<<(ostream&, const Course&);
  friend istream& operator>>(istream&, Course&);
public:
  Course(string n = "Unknown", string t = "Unknown", 
         unsigned l = 0, unsigned s = 0, unsigned mwd = 0); 
  string Name() const { return name; }
  string Teacher() const { return teacher; }
  unsigned Students() const { return students; }
  unsigned Lectures() const { return lectures; }
  unsigned MinWorkingDays() const { return min_working_days; }
  unsigned StartIndex() const { return start_index; }
  void SetStartIndex(unsigned si)  { start_index = si; }
protected:
  string name, teacher;
  unsigned lectures, students, min_working_days;
  unsigned start_index; // index of the first lecture in the global order of lectures
};

class Curriculum 
{  
  friend ostream& operator<<(ostream&, const Curriculum&);
public:
  Curriculum(string n = "Unknown") : name(n) {}
  const string& Name() const { return name; }
  void SetName(const string& n) { name = n; }
  unsigned Size() const { return members.size(); }
  void AddMember(unsigned e) { members.push_back(e); }
  void AddCourse(string c) { courses.push_back(c); }
  unsigned operator[](unsigned i) const { return members[i]; }
private:
  string name;
  vector<unsigned> members;
  vector<string> courses; // these are the names of the courses included in the curriculum
};

class Room
{
  friend ostream& operator<<(ostream&, const Room&);
  friend istream& operator>>(istream&, Room&);
public:
  Room(string n = "Unknown", unsigned c = 0) { name = n; capacity = c;}
  string Name() const { return name; }
  unsigned Capacity() const { return capacity; }
private:
  string name;
  unsigned capacity;
};

class Faculty
{
  friend ostream& operator<<(ostream&, const Faculty&);
public:
  Faculty() = default;
  static Faculty read(istream& is); // reads an .ectt instance
  
  unsigned Courses() const { return courses; }
  unsigned Rooms() const { return rooms; }
  unsigned Periods() const { return periods; }
  unsigned PeriodsPerDay() const { return periods_per_day; }
  unsigned Days() const { return periods/periods_per_day; }
  unsigned TotalLectures() const { return total_lectures; }

  bool  Available(unsigned c, unsigned p) const { return availability[c][p]; } 
  unsigned  AvailablePeriods(unsigned c) const { return available_periods[c].size(); } 
  unsigned  AvailablePeriod(unsigned c, unsigned i) const { return available_periods[c][i]; } 
  unsigned  AdequateRooms(unsigned c) const { return adequate_rooms[c].size(); } 
  unsigned  AdequateRoom(unsigned c, unsigned i) const { return adequate_rooms[c][i]; } 
  bool Conflict(unsigned c1, unsigned c2) const { return conflict[c1][c2]; } 
  const Course& CourseVector(int i) const { return course_vect[i]; }
  const Room& RoomVector(int i) const { return room_vect[i]; }
  const Curriculum& CurriculaVector(int i) const { return curricula_vect[i]; }
  
  bool CurriculumMember(unsigned c, unsigned g) const { return course_curriculum_membership[c][g]; }
  unsigned CourseConflicts(unsigned c) const { return conflict_list[c].size(); }
  unsigned CourseConflict(unsigned c, unsigned a) const { return conflict_list[c][a]; }

  unsigned CourseCurricula(unsigned c) const { return curricula_list[c].size(); }
  unsigned CourseCurriculum(unsigned c, unsigned a) const { return curricula_list[c][a]; }

  unsigned LectureCourse(unsigned l) const { return lecture_position[l].first; }
  unsigned LecturePosition(unsigned l) const { return lecture_position[l].second; }

  int RoomIndex(string) const; 
  int CourseIndex(string) const;
  int CurriculumIndex(string) const;
  unsigned Curricula() const { return curricula; }
  string Name() const { return name; }

  static constexpr unsigned MIN_WORKING_DAYS_COST = 5;
  static constexpr unsigned ISOLATED_LECTURES_COST = 2;
  static constexpr unsigned STABILITY_COST = 1;
protected:
  void Load(istream& is);
  void AddConflict(unsigned c1, unsigned c2);
  string name; 
  unsigned rooms, courses, periods, periods_per_day, curricula;
  unsigned total_lectures;
  
  // data objects
  vector<Course> course_vect;
  vector<Room> room_vect;
  vector<Curriculum> curricula_vect;

  // availability and conflicts constraints
  vector<vector<bool>> availability; // Courses X Periods
  vector<vector<unsigned>> available_periods; // list of available periods per course
  vector<vector<unsigned>> adequate_rooms; // list of rooms big enough per course
  vector<vector<bool>> conflict; // Courses X Courses
 
  // lists for accelerating access
  vector<vector<unsigned>> conflict_list;
  vector<vector<unsigned>> curricula_list;
  vector<vector<bool>> course_curriculum_membership;
  vector<pair<unsigned,unsigned>> lecture_position; // vector of size total_lectures: for each lecture gives the course and the number of order 
};

template <typename T>
inline void RemoveElement(vector<T>& v, T e)
{
  v.erase(remove(v.begin(), v.end(), e), v.end());
}

class TT_State
{  
  friend ostream& operator<<(ostream&, const TT_State&);
  friend istream& operator>>(istream&, TT_State&);
  friend bool operator==(const TT_State& st1, const TT_State& st2);
public:
  explicit TT_State(const Faculty &f);
  const Faculty& Input() const { return *in; }
  void Dump(ostream& os) const;
  int operator()(unsigned c, unsigned p) const { return timetable[c][p]; }
  int& operator()(unsigned c, unsigned p) { return timetable[c][p]; }
  void MoveLecture(unsigned course, unsigned lecture, unsigned from, unsigned to, unsigned old_room, unsigned new_room);
  void SwapLectures(unsigned course1, unsigned lecture_index1, unsigned period1, unsigned room1, 
                    unsigned course2, unsigned lecture_index2, unsigned period2, unsigned room2);

  int RoomLecture(unsigned r, unsigned p) const { return room_lecture[r][p]; }
  void SetRoomLecture(unsigned r, unsigned p, unsigned c) { room_lecture[r][p] = c; }

  unsigned CurriculumPeriodLectures(unsigned g, unsigned p) const { return curriculum_period_lectures[g][p]; }
  void IncCurriculumPeriodLectures(unsigned g, unsigned p) { curriculum_period_lectures[g][p]++; }
  void DecCurriculumPeriodLectures(unsigned g, unsigned p) { curriculum_period_lectures[g][p]--; }

  unsigned CourseDailyLectures(unsigned c, unsigned d) const { return course_daily_lectures[c][d]; }
  void IncCourseDailyLectures(unsigned c, unsigned d) { course_daily_lectures[c][d]++; }
  void DecCourseDailyLectures(unsigned c, unsigned d) { course_daily_lectures[c][d]--; }

  unsigned WorkingDays(unsigned c) const { return working_days[c]; }
  bool InsufficientWorkingDays(unsigned c) const { return working_days[c] < in->CourseVector(c).MinWorkingDays(); }
  void UpdateWorkingDayData(unsigned course, unsigned from_day, unsigned to_day);
  unsigned MinWorkingDaysViolations() const { return min_working_days_violation_list.size(); }
  unsigned MinWorkingDaysViolation(unsigned i) const { return min_working_days_violation_list[i]; }
  unsigned CapacityViolations() const { return capacity_violation_list.size(); }
  unsigned CapacityViolation(unsigned i) const { return capacity_violation_list[i]; }
  unsigned CoursePeriodConflicts(unsigned c, unsigned p) const { return course_period_conflicts[c][p]; }
  unsigned StabilityViolations() const { return stability_violation_list.size(); }
  unsigned StabilityViolation(unsigned i) const { return stability_violation_list[i]; }

  unsigned LectureRoom(unsigned c, unsigned l) const { return lecture_room[c][l]; }
  unsigned LecturePeriod(unsigned c, unsigned l) const { return lecture_period[c][l]; }
  unsigned CoursePeriodPosition(unsigned c, unsigned p) const;
  unsigned CourseRoom(unsigned c, unsigned r) const { return course_rooms[c][r]; }
  unsigned UsedRooms(unsigned c) const { return used_rooms[c]; }
  unsigned ConflictingCourse(unsigned c, unsigned p) const;
  int IsolatedLecturesRemoveCost(unsigned g, unsigned p) const;
  int IsolatedLecturesAddCost(unsigned g, unsigned p) const;

  void UpdateRedundantStateData(); 
  // EL4 port (audit): whether the redundant data agree with a recomputation
  // from the timetable, and the timetable is well formed.
  bool CheckRedundantData(string* why = nullptr) const;
  void ResetState();
protected:

  const Faculty* in;  
  vector<vector<int>> timetable;  // (courses X periods) timetable matrix, -1 for no-lecture

  // redundant data
  //  vector<vector<unsigned>> room_lectures; // number of lectures per room in the same period (should be 0 or 1) REMOVED: in the current version, RoomOccupation is never violated
  vector<vector<int>> room_lecture; // course of the lecture in the (room,period) pair, -1 if empty
  vector<vector<unsigned>> curriculum_period_lectures; // number of lectures per curriculum in the same period (should be 0 or 1)
  vector<vector<unsigned>> course_daily_lectures; // number of lectures per course per day
  vector<unsigned> working_days; // number of days of lecture per course
  vector<vector<unsigned>> lecture_room; // rooms used for the lectures of a course
  vector<vector<unsigned>> lecture_period; // periods used for the lectures of a course
  // cost component oriented data
  vector<unsigned> min_working_days_violation_list; // list of courses violating the min working day soft constraint
  vector<unsigned> capacity_violation_list; // list of lectures violating the capacity soft constraint
  vector<vector<unsigned>> course_period_conflicts; // number of conflicts for each course in each period
  vector<vector<unsigned>> course_rooms; // number of lectures of the course in the room
  vector<unsigned> used_rooms; // number of used rooms for course (number of non-zeros of course_rooms)
  vector<unsigned> stability_violation_list; // list of courses violating the capacity soft constraint
};
} // namespace ctt
#endif
