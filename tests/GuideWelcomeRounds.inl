namespace guide=guided_walkthrough;
static void WelcomeFlags(const fs::path &root) {
  struct Test {const char *label,*value;bool on;};
  constexpr Test inputs[]={
    {"pending-plus-text","1later",false},{"negative-flag","-1",false},
    {"hexadecimal-flag","0x1",false},{"integer-two","2",false},
    {"overflow-flag","4294967297",false},{"decimal-flag","1.5",false},
    {"zero-flag","0",false},{"one-flag","1",true},
    {"padded-flag","0001",true},{"quoted-flag","\"1\"",true},
    {"empty-flag","",false},{"absent-flag",nullptr,false}
  };
  for(const auto &input:inputs) {
    Case(input.label);
    const auto path=root/(std::string(input.label)+".ini");
    std::string text="[guide]\r\nread_welcome=3\r\n";
    if(input.value)text+=std::string("welcome_handled=")+input.value+"\r\nwelcome_pending="+input.value+"\r\n";
    WriteBytes(path,text);
    const auto state=guide::LoadState(path);
    Check(state.welcomeHandled==input.on,"Only a valid true flag can dismiss a pending welcome");
    Check(state.welcomePending==input.on,"Do not show an unexpected welcome for malformed settings");
    Check(state.readRevisions.at(0)==3 && ReadBytes(path)==text,"Loading a flag preserves stored progress and settings");
  }
}
static void GuideRound(const fs::path &root,const WorkflowSample &row,unsigned n) {
  const auto data=root/row.client,path=data/L"config.ini";
  const auto &topics=guide::Catalog();
  const auto index=n+1,neighbor=index+1;
  if(neighbor>=topics.size()) throw std::runtime_error("Guide catalog too short");
  Check(guide::IsFreshDataFolder(data),"Missing client data folder is a fresh start");
  fs::create_directories(data);
  const auto key=[](const guide::Topic &topic){return L"read_"+std::wstring(topic.id);};
  const bool pending=n%2==0;
  const auto value=pending?L"1junk":L"0001";
  const auto future=topics[neighbor].revision+100+n;
  Check(cp::ApplyIniMutationsAtomically(path,{{L"guide",L"welcome_pending",L"1"},
        {L"guide",L"welcome_handled",value},{L"guide",key(topics[index]),L"0"},
        {L"guide",key(topics[neighbor]),std::to_wstring(future)},{L"settings",L"browser",L"edge"}}),
        "Store one unread topic next to a later revision from another build");
  const auto before=guide::LoadState(path);
  Check(!guide::IsFreshDataFolder(data) && before.welcomePending && before.welcomeHandled!=pending &&
        guide::IsUnread(before,index) && !guide::IsUnread(before,neighbor),
        "Separate pending welcome from a malformed dismissal and future revisions");
  const auto changes=guide::ReadTopicMutations(before,index,true);
  Check(cp::ApplyIniMutationsAtomically(path,changes),"Acknowledge the selected guide topic along with the welcome");
  const auto result=guide::LoadState(path);
  Check(result.welcomeHandled && !result.welcomePending && result.readRevisions.at(index)==topics[index].revision &&
        result.readRevisions.at(neighbor)==future,"Acknowledge exactly one topic without downgrading adjacent progress");
  const auto remaining=guide::UnreadAnnouncementIndices(result);
  Check(std::find(remaining.begin(),remaining.end(),index)==remaining.end() &&
        std::find(remaining.begin(),remaining.end(),neighbor)==remaining.end() &&
        guide::ReadTopicMutations(result,index,false).empty() &&
        guide::ReadTopicMutations(result,neighbor,false).empty(),"No repeat announcement or redundant save after restart");
}
