// File CTT_Helpers.hh
#ifndef CTT_HELPERS_HH
#define CTT_HELPERS_HH
#include "CTT_Data.hh"
#include <easylocal.hh>

using namespace EasyLocal::Core;

// Solution Manager 
class TT_SolutionManager : public SolutionManager<Faculty,TT_State> 
{
public:
  TT_SolutionManager(const Faculty &in)
    : SolutionManager<Faculty,TT_State>(in, "TTSolutionManager")  {} 
  void RandomState(TT_State&) override;   
  bool CheckConsistency(const TT_State& st) const override;
  void DumpState(const TT_State& st, ostream& os) const override { st.Dump(os); }
protected:
  void ResetState(TT_State& as);
  bool TryRandomState(TT_State&);   
}; 

// Cost Components
class Conflicts : public CostComponent<Faculty,TT_State> 
{
public:
  Conflicts(const Faculty & in, int w, bool hard) : CostComponent<Faculty,TT_State>(in,w,hard,"CourseConflicts") {}
  int ComputeCost(const TT_State& st) const override;
  void PrintViolations(const TT_State& st, ostream& os = cout) const override;
};

// class  RoomOccupation: public CostComponent<Faculty,TT_State> REMOVED (never violated in the current version)

class RoomCapacity : public CostComponent<Faculty,TT_State> 
{
public:
  RoomCapacity(const Faculty & in, int w, bool hard) : CostComponent<Faculty,TT_State>(in,w,hard,"RoomCapacity") {}
  int ComputeCost(const TT_State& st) const override;
  void PrintViolations(const TT_State& st, ostream& os = cout) const override;
};

class  MinWorkingDays: public CostComponent<Faculty,TT_State> 
{
public:
  MinWorkingDays(const Faculty & in, int w, bool hard) : CostComponent<Faculty,TT_State>(in,w,hard,"MinWorkingDays") {}
  int ComputeCost(const TT_State& st) const override;
  void PrintViolations(const TT_State& st, ostream& os = cout) const override;
};

class  IsolatedLectures: public CostComponent<Faculty,TT_State> 
{
public:
  IsolatedLectures(const Faculty & in, int w, bool hard) : CostComponent<Faculty,TT_State>(in,w,hard,"IsolatedLectures") {}
  int ComputeCost(const TT_State& st) const override;
  void PrintViolations(const TT_State& st, ostream& os = cout) const override;
};

class RoomStability : public CostComponent<Faculty,TT_State> 
{
public:
  RoomStability(const Faculty & in, int w, bool hard) : CostComponent<Faculty,TT_State>(in,w,hard,"RoomStability") {}
  int ComputeCost(const TT_State& st) const override;
  void PrintViolations(const TT_State& st, ostream& os = cout) const override;
};

// MoveLecture Neighborhood Explorer: for the Initial solution procedure
class MoveLecture
{
  friend bool operator==(const MoveLecture& m1, const MoveLecture& m2);
  friend bool operator!=(const MoveLecture& m1, const MoveLecture& m2);
  friend bool operator<(const MoveLecture& m1, const MoveLecture& m2);
  friend ostream& operator<<(ostream& os, const MoveLecture& c);
  friend istream& operator>>(istream& is, MoveLecture& c);
public:
  MoveLecture();
  unsigned course, from, from_index, to, old_room, new_room;
  // enumerated attributes: course, from_index, to, new_room
};

class TT_MoveLectureNeighborhoodExplorer
  : public NeighborhoodExplorer<Faculty,TT_State,MoveLecture> 
{
public:
  TT_MoveLectureNeighborhoodExplorer(const Faculty & pin, SolutionManager<Faculty,TT_State>& psm)  
    : NeighborhoodExplorer<Faculty,TT_State,MoveLecture>(pin, psm, "TT_MoveLectureNeighborhoodExplorer") {} 
  void RandomMove(const TT_State&, MoveLecture&) const override;          
  bool FeasibleMove(const TT_State&, const MoveLecture&) const override;  
  void MakeMove(TT_State&,const MoveLecture&) const override;             
  void FirstMove(const TT_State&,MoveLecture&) const override;  
  bool NextMove(const TT_State&,MoveLecture&) const override;   
protected:
  bool AnyNextMove(const TT_State&,MoveLecture&) const;   
  void FirstNewRoom(const TT_State& st, MoveLecture& mv) const; 
  void FirstToPeriod(const TT_State& st, MoveLecture& mv) const; 
  void FirstFromPeriod(const TT_State& st, MoveLecture& mv) const; 
  bool NextNewRoom(const TT_State& st, MoveLecture& mv) const;
  bool NextToPeriod(const TT_State& st, MoveLecture& mv) const; 
  bool NextFromPeriod(const TT_State& st, MoveLecture& mv) const; 

};

class MoveLectureDeltaConflicts
  : public DeltaCostComponent<Faculty,TT_State,MoveLecture>
{
public:
  MoveLectureDeltaConflicts(const Faculty & in, Conflicts& cc) 
    : DeltaCostComponent<Faculty,TT_State,MoveLecture>(in,cc,"MoveLectureDeltaConflicts") {}
  int ComputeDeltaCost(const TT_State& st, const MoveLecture& sw) const override;
};

class MoveLectureDeltaRoomCapacity
  : public DeltaCostComponent<Faculty,TT_State,MoveLecture>
{
public:
  MoveLectureDeltaRoomCapacity(const Faculty & in, RoomCapacity& cc)  
    : DeltaCostComponent<Faculty,TT_State,MoveLecture>(in,cc,"MoveLectureDeltaRoomCapacity") {}
  int ComputeDeltaCost(const TT_State& st, const MoveLecture& sw) const override;
};

class MoveLectureDeltaMinWorkingDays
  : public DeltaCostComponent<Faculty,TT_State,MoveLecture>
{
public:
  MoveLectureDeltaMinWorkingDays(const Faculty & in, MinWorkingDays& cc)  
    : DeltaCostComponent<Faculty,TT_State,MoveLecture>(in,cc,"MoveLectureDeltaMinWorkingDays") {}
  int ComputeDeltaCost(const TT_State& st, const MoveLecture& sw) const override;
};

class MoveLectureDeltaIsolatedLectures
  : public DeltaCostComponent<Faculty,TT_State,MoveLecture>
{
public:
  MoveLectureDeltaIsolatedLectures(const Faculty & in, IsolatedLectures& cc)  
    : DeltaCostComponent<Faculty,TT_State,MoveLecture>(in,cc,"MoveLectureDeltaIsolatedLectures") {}
  int ComputeDeltaCost(const TT_State& st, const MoveLecture& sw) const override;
};

class MoveLectureDeltaRoomStability
  : public DeltaCostComponent<Faculty,TT_State,MoveLecture>
{
public:
  MoveLectureDeltaRoomStability(const Faculty & in, RoomStability& cc)  
    : DeltaCostComponent<Faculty,TT_State,MoveLecture>(in,cc,"MoveLectureDeltaRoomStability") {}
  int ComputeDeltaCost(const TT_State& st, const MoveLecture& sw) const override;
};

// SwapLectures Neighborhood Explorer: for the Initial solution procedure
class SwapLectures
{
  friend ostream& operator<<(ostream& os, const SwapLectures& c);
  friend istream& operator>>(istream& is, SwapLectures& c);
  friend bool operator==(const SwapLectures& m1, const SwapLectures& m2);
  friend bool operator!=(const SwapLectures& m1, const SwapLectures& m2);
  friend bool operator<(const SwapLectures& m1, const SwapLectures& m2);
 public:
  SwapLectures() = default;
  unsigned course1, period1, lecture_index1, room1;
  unsigned course2, period2, lecture_index2, room2;
};

class TT_SwapLecturesNeighborhoodExplorer
  : public NeighborhoodExplorer<Faculty,TT_State,SwapLectures> 
{
 public:
  TT_SwapLecturesNeighborhoodExplorer(const Faculty & pin, SolutionManager<Faculty,TT_State>& psm)  
  : NeighborhoodExplorer<Faculty,TT_State,SwapLectures>(pin, psm, "TT_SwapLecturesNeighborhoodExplorer") {}
  void RandomMove(const TT_State&, SwapLectures&) const override;    
  bool FeasibleMove(const TT_State&, const SwapLectures&) const override;
  void MakeMove(TT_State&,const SwapLectures&) const override; 
  void FirstMove(const TT_State&,SwapLectures&) const override;
  bool NextMove(const TT_State&,SwapLectures&) const override;
 private:
  bool FirstPeriod2(const TT_State& as, SwapLectures& mv) const; 
  bool NextPeriod2(const TT_State& as, SwapLectures& mv) const;
  bool FirstCourse2(const TT_State& as, SwapLectures& mv) const;
  bool NextCourse2(const TT_State& as, SwapLectures& mv) const;
  bool FirstPeriod1(const TT_State& as, SwapLectures& mv) const;
  bool NextPeriod1(const TT_State& as, SwapLectures& mv) const;
};

class SwapLecturesDeltaConflicts
  : public DeltaCostComponent<Faculty,TT_State,SwapLectures>
{
public:
  SwapLecturesDeltaConflicts(const Faculty & in, Conflicts& cc) 
    : DeltaCostComponent<Faculty,TT_State,SwapLectures>(in,cc,"SwapLecturesDeltaConflicts") {}
  int ComputeDeltaCost(const TT_State& st, const SwapLectures& sw) const override;
};

class SwapLecturesDeltaRoomCapacity
  : public DeltaCostComponent<Faculty,TT_State,SwapLectures>
{
public:
  SwapLecturesDeltaRoomCapacity(const Faculty & in, RoomCapacity& cc)  
    : DeltaCostComponent<Faculty,TT_State,SwapLectures>(in,cc,"SwapLecturesDeltaRoomCapacity") {}
  int ComputeDeltaCost(const TT_State& st, const SwapLectures& sw) const override;
};

class SwapLecturesDeltaMinWorkingDays
  : public DeltaCostComponent<Faculty,TT_State,SwapLectures>
{
public:
  SwapLecturesDeltaMinWorkingDays(const Faculty & in, MinWorkingDays& cc)  
    : DeltaCostComponent<Faculty,TT_State,SwapLectures>(in,cc,"SwapLecturesDeltaMinWorkingDays") {}
  int ComputeDeltaCost(const TT_State& st, const SwapLectures& sw) const override;
};

class SwapLecturesDeltaIsolatedLectures
  : public DeltaCostComponent<Faculty,TT_State,SwapLectures>
{
public:
  SwapLecturesDeltaIsolatedLectures(const Faculty & in, IsolatedLectures& cc)  
    : DeltaCostComponent<Faculty,TT_State,SwapLectures>(in,cc,"SwapLecturesDeltaIsolatedLectures") {}
  int ComputeDeltaCost(const TT_State& st, const SwapLectures& sw) const override;
};

class SwapLecturesDeltaRoomStability
  : public DeltaCostComponent<Faculty,TT_State,SwapLectures>
{
public:
  SwapLecturesDeltaRoomStability(const Faculty & in, RoomStability& cc)  
    : DeltaCostComponent<Faculty,TT_State,SwapLectures>(in,cc,"SwapLecturesDeltaRoomStability") {}
  int ComputeDeltaCost(const TT_State& st, const SwapLectures& sw) const override;
};

// Kick Neighborhood Explorer: for main search
enum class KickType {MIN_WORKING_DAYS, CRITICAL_COURSE, CAPACITY, STABILITY, UNBIASED};

class Kick
{ // move lecture 1 to a new pair (period,room) 
  // if the room is occupied, move the occupying lecture somewhere else
  // considers the options period1 = period2, period2 = period3, and period1 = period3 (i.e. swap)
  friend ostream& operator<<(ostream& os, const Kick& c);
  friend istream& operator>>(istream& is, Kick& c);
  friend bool operator==(const Kick& m1, const Kick& m2);
  friend bool operator!=(const Kick& m1, const Kick& m2);
  friend bool operator<(const Kick& m1, const Kick& m2);
 public:
  Kick() = default;
  unsigned course1, period1, lecture_index1, room1;
  int course2 = -1; // -1 if second leg does not exists
  unsigned period2, lecture_index2, room2;  
  unsigned period3, room3; 
  KickType type;
  bool swap_move; 
#ifndef ENHANCED
  bool adequate_room_move;
#endif
};

class TT_KickNeighborhoodExplorer
  : public NeighborhoodExplorer<Faculty,TT_State,Kick> 
{
 public:
  TT_KickNeighborhoodExplorer(const Faculty &, SolutionManager<Faculty,TT_State>&, double mwd_bias, double cc_bias, 
#ifndef ENHANCED
    double rc_bias, double ar_bias, 
#endif
  double rs_bias, double s_bias);
  void RandomMove(const TT_State&, Kick&) const override;    
  bool FeasibleMove(const TT_State&, const Kick&) const override;
  void MakeMove(TT_State&,const Kick&) const override; 
  void FirstMove(const TT_State&,Kick&) const override;
  bool NextMove(const TT_State&,Kick&) const override;
 private:
  bool AnyRandomMove(const TT_State&, Kick&) const;    
  bool AnyNextMove(const TT_State&,Kick&) const;
  bool KickCreatesConflict(const TT_State&, const Kick&) const;
  bool SwapCreatesConflict(const TT_State&, const Kick&) const;
  
  void RandomType(const TT_State& st, Kick& mv) const;
  void RandomFirstLecture(const TT_State& st, Kick& mv) const;
  bool RandomTargetSlot(const TT_State& st, Kick& mv) const;
  bool RandomKickPart(const TT_State& st, Kick& mv) const;

  double min_working_days_bias; // bias towards moves that target as course1 a course with a violation of min_working_days 
  double critical_course_bias;  // bias toward course1 being a course inserted in a number of curricula above the threshold
#ifndef ENHANCED
  double capacity_bias; // bias towards moves that target as lecture1 a lecture with a violation of capacity
  double adequate_room_bias; // bias towards moves that select an adequate room for both lectures
#endif
  double stability_bias; // bias towards moves that target as lecture1 a lecture with a violation of stability
  double swap_bias; // bias toward swap moves  period3 = period1 (independently of period1 = period2 or not)
   // NOTE: this is the probability to try a swap, if it is not feasible, it is replaced by a standard Kick
};

class KickDeltaRoomCapacity
  : public DeltaCostComponent<Faculty,TT_State,Kick>
{
public:
  KickDeltaRoomCapacity(const Faculty & in, RoomCapacity& cc)  
    : DeltaCostComponent<Faculty,TT_State,Kick>(in,cc,"KickDeltaRoomCapacity") {}
  int ComputeDeltaCost(const TT_State& st, const Kick& sw) const override;
};

class KickDeltaMinWorkingDays
  : public DeltaCostComponent<Faculty,TT_State,Kick>
{
public:
  KickDeltaMinWorkingDays(const Faculty & in, MinWorkingDays& cc)  
    : DeltaCostComponent<Faculty,TT_State,Kick>(in,cc,"KickDeltaMinWorkingDays") {}
  int ComputeDeltaCost(const TT_State& st, const Kick& sw) const override;
};

class KickDeltaIsolatedLectures
  : public DeltaCostComponent<Faculty,TT_State,Kick>
{
public:
  KickDeltaIsolatedLectures(const Faculty & in, IsolatedLectures& cc)  
    : DeltaCostComponent<Faculty,TT_State,Kick>(in,cc,"KickDeltaIsolatedLectures") {}
  int ComputeDeltaCost(const TT_State& st, const Kick& sw) const override;
};

class KickDeltaRoomStability
  : public DeltaCostComponent<Faculty,TT_State,Kick>
{
public:
  KickDeltaRoomStability(const Faculty & in, RoomStability& cc)  
    : DeltaCostComponent<Faculty,TT_State,Kick>(in,cc,"KickDeltaRoomStability") {}
  int ComputeDeltaCost(const TT_State& st, const Kick& sw) const override;
};
#endif
