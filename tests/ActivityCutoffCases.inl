namespace activity=client_activity;
struct CalendarDay {WORD year,month,day;};
static uint64_t ActivityTime(CalendarDay input,unsigned remainder) {
  SYSTEMTIME clock{input.year,input.month,0,input.day,21,52,38,777};
  FILETIME ft{};
  if (!SystemTimeToFileTime(&clock,&ft) || remainder>=10000) throw std::runtime_error("Invalid fixture clock");
  return activity::ToTicks(ft)+remainder;
}
static void ActivityCutoffs() {
  const auto now=CalendarDay{2024,5,31},old=CalendarDay{2024,2,29};
  for (unsigned units : {0u,1u,87u,2499u,5000u,9999u}) {
    const auto current=ActivityTime(now,units),boundary=ActivityTime(old,units);
    Case("three-month-precision-"+std::to_string(units));
    Check(activity::ThreeMonthsBefore(current)==boundary,"Calendar subtraction retains FILETIME ticks at leap-month end");
    Check(activity::IsInactive({boundary,false},current),"Exact three-month activity cutoff is eligible");
    Check(activity::IsInactive({boundary,true},current),"The corresponding baseline grace period has expired");
    Check(!activity::IsInactive({boundary+1,false},current),"One tick inside the window remains recent");
  }
}
static void ActivityRound(const fs::path &root,unsigned n) {
  struct Sample { const char *label;CalendarDay now,then;};
  constexpr Sample tests[]={
    {"pilot-december",{2026,12,17},{2026,9,17}},
    {"year-crossing",{2027,1,1},{2026,10,1}},
    {"november-end",{2027,2,28},{2026,11,28}},
    {"march-leap-predecessor",{2024,3,31},{2023,12,31}},
    {"nonleap-century",{2100,5,30},{2100,2,28}},
    {"leap-century",{2000,5,30},{2000,2,29}},
    {"july-end",{2029,7,31},{2029,4,30}},
    {"august-end",{2029,8,31},{2029,5,31}},
    {"september-end",{2030,9,30},{2030,6,30}},
    {"december-end",{2032,12,31},{2032,9,30}},
    {"leap-anniversary",{2028,2,29},{2027,11,29}}};
  const auto &row=tests[n];
  const auto now=ActivityTime(row.now,99+827*n),cut=ActivityTime(row.then,99+827*n);
  Case(std::string("activity-")+row.label);
  const auto current=root/L"First",renamed=root/L"Moved";
  fs::create_directory(current);
  const activity::Record baseline{cut,true},opened{cut+1,false};
  Check(activity::ThreeMonthsBefore(now)==cut && activity::IsInactive(baseline,now) &&
        !activity::IsInactive(opened,now),"Use the correct month, year, day and tick for inactivity");
  Check(activity::Write(current,baseline,true) && activity::Read(current)==baseline,"Create the initial baseline");
  Check(activity::Write(current,opened) && activity::Read(current)==opened,"Record the first use one tick past cutoff");
  fs::rename(current,renamed);
  fs::create_directory(current);
  Check(activity::Write(renamed,baseline,true) && activity::Read(renamed)==opened,
        "Baseline initialization cannot reset a renamed client");
  Check(activity::Write(current,baseline,true) && activity::Read(current)==baseline &&
        activity::Read(renamed)==opened,"Reuse of a client name never transfers activity history");
  const auto exact=ReadBytes(renamed/activity::kFileName);
  Check(!activity::Write(renamed,{0,true}) && ReadBytes(renamed/activity::kFileName)==exact,
        "An invalid timestamp cannot overwrite real history");
}
