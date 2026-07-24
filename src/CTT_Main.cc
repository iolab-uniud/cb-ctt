#include "CTT_Helpers.hh"
#include <map>

using namespace EasyLocal::Debug;
void InitialSolution(SimpleLocalSearch<Faculty, TT_State>&  solver, SimpleLocalSearch<Faculty, TT_State>&  solverH, SolverResult<Faculty,TT_State>& result, double& time);
unsigned long GetNumberIterations(unsigned long timeout, const string& instance); 

int main(int argc, const char* argv[])
{
  ParameterBox main_parameters("main", "Main Program options");

  // General parameters
  Parameter<string> instance("instance", "Input instance", main_parameters); 
  Parameter<unsigned> seed("seed", "Random seed", main_parameters);
  Parameter<string> method("method", "Solution method (empty for tester)", main_parameters);   
  Parameter<string> init_state("init_state", "Initial state (to be read from file)", main_parameters);
  Parameter<string> output_file("output_file", "Write the output to a file (filename required)", main_parameters);
  Parameter<double> swap_rate("swap_rate", "Swap rate", main_parameters);
  Parameter<bool> irace("irace", "IRace mode", main_parameters);
  Parameter<int> timeout("timeout", "Global timeout", main_parameters);
  Parameter<unsigned long> virtual_timeout("virtual_timeout", "Timeout used to scale the number of iterations", main_parameters);
  // Biases
  Parameter<double> mwd_bias("mwd_bias", "Bias toward moves that target mwd violations", main_parameters);
  Parameter<double> critical_course_bias("critical_course_bias", "Bias toward moves that target critical courses", main_parameters);
  Parameter<unsigned> critical_course_threshold("critical_course_threshold", "Critical course threshold", main_parameters);
  Parameter<double> capacity_bias("capacity_bias", "Bias toward moves that target capacity violations", main_parameters);
  Parameter<double> adequate_room_bias("adequate_room_bias", "Bias toward moves that aim to adequate rooms", main_parameters);
  Parameter<double> stability_bias("stability_bias", "Bias toward moves that target stability violations", main_parameters);
  Parameter<double> swap_bias("swap_bias", "Bias toward swap moves inside Kick", main_parameters);

  swap_rate = 0.43;
  mwd_bias = 0.202;
  capacity_bias = 0.0;
  adequate_room_bias = 1.0;
  stability_bias = 0.146;
  critical_course_bias = 0.122;
  critical_course_threshold = 3;
  swap_bias = 0.803;
  irace = false;

  CommandLineParameters::Parse(argc, argv, false, true);
  if (!instance.IsSet())
  {
    cerr << "Error: --main::instance option must always be set" << endl;
    return 1;
  }
 
  Faculty in(instance,{5,2,1}, critical_course_threshold);
  TT_State out(in);

  if (in.TotalLectures() == in.Periods() * in.Rooms())
  { // if the occupation is 100%, only swaps are possible (happens only in instance test4)
    swap_rate = 1.0;
    swap_bias = 1.0;
  }

  unsigned initial_seed;
  if (seed.IsSet())
  {
    initial_seed = seed;
    Random::SetSeed(initial_seed);
  }
  else
    initial_seed = Random::GetSeed();

  Conflicts cc1(in, 1, true);  // the other hard constraints are never violated (cc2 does not exist anymore)
  RoomCapacity cc3(in, 1, false); 
  MinWorkingDays cc4(in, in.MIN_WORKING_DAYS_COST, false);
  IsolatedLectures cc5(in, in.ISOLATED_LECTURES_COST,false);
  RoomStability cc6(in, in.STABILITY_COST,false);

  MoveLectureDeltaConflicts mdcc1(in, cc1);
  MoveLectureDeltaRoomCapacity mdcc3(in, cc3);
  MoveLectureDeltaMinWorkingDays mdcc4(in, cc4);
  MoveLectureDeltaIsolatedLectures mdcc5(in, cc5);
  MoveLectureDeltaRoomStability mdcc6(in, cc6);

  SwapLecturesDeltaConflicts sdcc1(in, cc1);
  SwapLecturesDeltaRoomCapacity sdcc3(in, cc3);
  SwapLecturesDeltaMinWorkingDays sdcc4(in, cc4);
  SwapLecturesDeltaIsolatedLectures sdcc5(in, cc5);
  SwapLecturesDeltaRoomStability sdcc6(in, cc6);

  KickDeltaRoomCapacity kdcc3(in, cc3);
  KickDeltaMinWorkingDays kdcc4(in, cc4);
  KickDeltaIsolatedLectures kdcc5(in, cc5);
  KickDeltaRoomStability kdcc6(in, cc6);

  TT_SolutionManager tt_sm(in), tt_smH(in), tt_smS(in);
  TT_MoveLectureNeighborhoodExplorer tt_mnhe(in, tt_sm), tt_mnheH(in, tt_smH);
  TT_SwapLecturesNeighborhoodExplorer tt_snhe(in, tt_sm), tt_snheH(in, tt_smH);
  TT_KickNeighborhoodExplorer tt_knheS(in, tt_smS, mwd_bias, critical_course_bias, 
#ifndef ENHANCED
    capacity_bias, adequate_room_bias, 
#endif
    stability_bias, swap_bias);
  
  tt_sm.AddCostComponent(cc1);
  tt_smH.AddCostComponent(cc1);
  tt_sm.AddCostComponent(cc3);
  tt_sm.AddCostComponent(cc4);
  tt_sm.AddCostComponent(cc5);
  tt_sm.AddCostComponent(cc6);

  tt_smS.AddCostComponent(cc3);
  tt_smS.AddCostComponent(cc4);
  tt_smS.AddCostComponent(cc5);
  tt_smS.AddCostComponent(cc6);
  
  tt_mnhe.AddDeltaCostComponent(mdcc1);
  tt_mnheH.AddDeltaCostComponent(mdcc1);
  tt_mnhe.AddDeltaCostComponent(mdcc3);
  tt_mnhe.AddDeltaCostComponent(mdcc4);
  tt_mnhe.AddDeltaCostComponent(mdcc5);
  tt_mnhe.AddDeltaCostComponent(mdcc6);

  tt_snhe.AddDeltaCostComponent(sdcc1);
  tt_snheH.AddDeltaCostComponent(sdcc1);
  tt_snhe.AddDeltaCostComponent(sdcc3);
  tt_snhe.AddDeltaCostComponent(sdcc4);
  tt_snhe.AddDeltaCostComponent(sdcc5);
  tt_snhe.AddDeltaCostComponent(sdcc6);

  tt_knheS.AddDeltaCostComponent(kdcc3);
  tt_knheS.AddDeltaCostComponent(kdcc4);
  tt_knheS.AddDeltaCostComponent(kdcc5);
  tt_knheS.AddDeltaCostComponent(kdcc6);
  
  SetUnionNeighborhoodExplorer<Faculty, TT_State, DefaultCostStructure<int>, decltype(tt_mnhe), decltype(tt_snhe)> tt_bnhe(in, tt_sm, "MoveOrSwap", tt_mnhe, tt_snhe, {1 - swap_rate, swap_rate});
  SetUnionNeighborhoodExplorer<Faculty, TT_State, DefaultCostStructure<int>, decltype(tt_mnheH), decltype(tt_snheH)> tt_bnheH(in, tt_smH, "MoveOrSwapH", tt_mnheH, tt_snheH, {1 - swap_rate, swap_rate});
  
  HillClimbing<Faculty, TT_State, decltype(tt_bnhe)::MoveType> tt_bhc(in, tt_sm, tt_bnhe, "BHC"); // for Stage 1 of initial solution procedure
  HillClimbing<Faculty, TT_State, decltype(tt_bnheH)::MoveType> tt_bhcH(in, tt_smH, tt_bnheH, "BHCH"); // for Stage 2 of initial solution procedure
  SimulatedAnnealing<Faculty, TT_State, Kick> tt_ksaS(in, tt_smS, tt_knheS, "KSA");
  SimulatedAnnealingTimeBased<Faculty, TT_State, Kick> tt_ksa_tb_S(in, tt_smS, tt_knheS, "KSAtb");

  // testers
  Tester<Faculty, TT_State> tester(in,tt_sm);
  MoveTester<Faculty, TT_State, MoveLecture> move_test(in,tt_sm,tt_mnhe, "MoveLecture move", tester); 
  MoveTester<Faculty, TT_State, SwapLectures> swap_test(in,tt_sm,tt_snhe, "SwapLectures move", tester); 
  MoveTester<Faculty, TT_State, decltype(tt_bnhe)::MoveType> move_swap_test(in,tt_sm,tt_bnhe, "MoveOrSwapLectures move", tester); 
  MoveTester<Faculty, TT_State, Kick> kick_test(in,tt_smS,tt_knheS, "Kick move", tester); 

  SimpleLocalSearch<Faculty, TT_State> tt_solver(in, tt_sm, "TT solver"), tt_solverH(in, tt_smH, "TT solverH"), tt_solverS(in, tt_smS, "TT solverS");
  SolverResult<Faculty,TT_State> result_s1(out), result(out);
  double time = 0.0;
  string instance_name = instance;
  instance_name = instance_name.substr(instance_name.find_last_of("/") + 1);
  instance_name = instance_name.substr(0, instance_name.find_last_of("."));
  Runner<Faculty, TT_State, DefaultCostStructure<int>> *used_runner = nullptr;
  if (!CommandLineParameters::Parse(argc, argv, true, false))
    return 1;

  if (!method.IsSet())
  {
    if (init_state.IsSet())		  
      tester.RunMainMenu(init_state);
    else
      tester.RunMainMenu();
  }
  else
  {
    if (method == "BHC-KSA")
    {
      tt_solver.SetRunner(tt_bhc);
      tt_solverH.SetRunner(tt_bhcH);
      tt_bhc.SetParameter("max_evaluations", 10000000UL);
      tt_bhc.SetParameter("max_idle_iterations", 10000000UL);
      tt_bhcH.SetParameter("max_evaluations", 10000000UL); 
      tt_bhcH.SetParameter("max_idle_iterations", 10000000UL); 
      InitialSolution(tt_solver, tt_solverH, result_s1, time);
      used_runner = &tt_ksaS;
      tt_solverS.SetRunner(tt_ksaS);   
      if (virtual_timeout.IsSet())
      {
        unsigned long iterations = GetNumberIterations(virtual_timeout, instance_name);
        tt_ksaS.SetParameter("max_evaluations", iterations);
      }     
    }
    else if (method == "BHC-KSAtb")
    {
      tt_solver.SetRunner(tt_bhc);
      tt_solverH.SetRunner(tt_bhcH);
      tt_bhc.SetParameter("max_evaluations", 10000000UL);
      tt_bhc.SetParameter("max_idle_iterations", 10000000UL);
      tt_bhcH.SetParameter("max_evaluations", 10000000UL);
      tt_bhcH.SetParameter("max_idle_iterations", 10000000UL);
      InitialSolution(tt_solver, tt_solverH, result_s1, time);
      used_runner = &tt_ksa_tb_S;
      tt_solverS.SetRunner(tt_ksa_tb_S);
      tt_ksa_tb_S.SetParameter("allowed_running_time", timeout - time);
    }
    else
      {
        cerr << "unrecognized method " << string(method) << endl;
        exit(1);
      }
    if (method == "BHC-KSA" || method == "BHC-KSAtb")
      result = tt_solverS.Resolve(result_s1.output);
    else // For one-stage methods (currently none present)
      result = tt_solver.Solve();
    out = result.output;
    if (irace)
       cout << result.cost.total << endl;
    else if (output_file.IsSet())
      {// writes the output in the file and one line of summary in cout (to be captured for a log file)
        ofstream os(output_file);
        os << out << endl;
        os << "Cost: " << result.cost.total << endl;
        os << "Time: " << result.running_time << endl;
        os.close();
        string  point = output_file;
        point = point.substr(point.find_last_of("_")+1);
        point = point.substr(0, point.find_last_of("."));
        cout << instance_name << "; " << point << "; " << string(method) 
             << "; " << result_s1.cost.violations << "; " << result.cost.violations << "; " << result.cost.total << "; " << time << "; " << result.running_time  << "; " << initial_seed << "; " << used_runner->Iteration();
        vector<CostComponent<Faculty,TT_State,int>*> vcc {&cc1, &cc3, &cc4, &cc5, &cc6};
        for (unsigned i = 0; i < vcc.size(); i++)
          cout << "; " << (*vcc[i]).Cost(out);
        cout << endl;
      }
    else
      { // NOTE: time of initial solution procedure not included
        cout << out << endl;
        cout << "Cost: " << result.cost.objective << endl;
        cout << "Violations: " << result.cost.violations << endl;
        cout << "Time: " << result.running_time << endl;
      }
  }
  return 0;
}

void InitialSolution(SimpleLocalSearch<Faculty, TT_State>&  solver, SimpleLocalSearch<Faculty, TT_State>&  solverH, SolverResult<Faculty,TT_State>& result, double& time)
{ // Run solverH as long as it finds a feasible solution (up to MAX_REPETITIONS and TIMEOUT), then run solver
  const int MAX_REPETITIONS = 20;
  const double TIMEOUT = 120.0;
  int repetitions = 0;
  do 
  {
    result = solverH.Solve(); 
    time += result.running_time;
    repetitions++;
  }
  while (result.cost.violations > 0 && repetitions < MAX_REPETITIONS && time < TIMEOUT);
  if (result.cost.violations != 0)
    throw runtime_error("Initial solution procedure did not produce a feasible state");
  result = solver.Resolve(result.output);
  time += result.running_time;
}

unsigned long GetNumberIterations(unsigned long timeout, const string& instance)
{ // for virtual timoeout
#ifdef ENHANCED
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
#else
  std::map<std::string, unsigned long> it_per_sec;
  throw invalid_argument("Virtual timeout not available if ENHANCED is not defined");
#endif
  auto it = it_per_sec.find(instance);
  if (it == it_per_sec.end()) 
    throw std::invalid_argument("GetNumberIterations: unknown instance '" + instance + "'");

  unsigned long iterations = timeout * it->second;
  return iterations;
}