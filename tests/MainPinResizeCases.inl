// Directly resize the private pin row between hidden, constrained and
// ordinary widths. No real window changes size and no input is generated.
static void CheckPinResize(unsigned n) {
  constexpr UINT resolutions[]={96,100,110,115,125,150,175,200,250,275,300};
  g_uiDpi=resolutions[n];
  const auto scale=[](int v){return ScaleByDpi(v,g_uiDpi);};
  const LONG x=scale(9+n),y=scale(9+n*2);
  const LONG regular=scale(420+n*7),thin=scale(4+3*n);
  const LONG icon=scale(20),pad=scale(6),height=scale(39),label=scale(15);
  const LONG exact=(icon+pad)*4+scale(36)+pad;
  bool contained=true,reachable=true,collapsed=true,restored=true;
  for(unsigned count:{5u+n,4u,1u,0u,6u}) {
    g_pinnedClients.clear();
    for(unsigned i=0;i<count;++i)g_pinnedClients.push_back(L"Private "+std::to_wstring(i));
    for(auto [w,h]:std::vector<std::pair<LONG,LONG>>{{regular,height},{thin,height},{0,height},
        {exact-1,height},{exact,height},{regular,label},{regular,label+icon-1},{regular,height}}) {
      g_rcPinnedArea={x,y,x+w,y+h};
      BuildPinnedClientRects();
      const auto row=GetPinnedClientRowRect(),overflow=g_rcPinnedOverflow;
      const auto buttons=g_pinnedClientRects;
      const LONG cy=(row.top+row.bottom)/2;
      const auto inside=[&](const RECT &rect) {
        return !IsRectEmpty(&rect) && rect.left>=row.left && rect.top>=row.top && rect.right<=row.right && rect.bottom<=row.bottom;
      };
      const bool outside=HitTestPinnedOverflow({row.right,cy}) || (w<pad+scale(36) && HitTestPinnedOverflow({row.left+pad+scale(36)-1,cy}));
      const bool ok=(!outside && (IsRectEmpty(&overflow)||inside(overflow)) &&
          std::all_of(buttons.begin(),buttons.end(),[&](const RECT &button) {
             return inside(button) && button.right-button.left>=pad+icon && button.bottom-button.top>=icon;
          }));
      if(!ok)std::cout<<"PIN_CLIP width="<<w<<" height="<<h<<" clients="<<count<<" slots="<<buttons.size()
                     <<" overflowRight="<<overflow.right<<" rowRight="<<row.right<<" outsideHit="<<outside<<std::endl;
      contained &= ok;
      if(!count || h<=label || w==0)collapsed &= buttons.empty() && IsRectEmpty(&overflow);
      if((w==regular || w==exact) && h==height) {
        restored &= buttons.size()==(std::min)(4u,count) && (IsRectEmpty(&overflow)!=FALSE)==(count<=4);
        for(size_t i=0;i<buttons.size();++i)
          reachable &= HitTestPinnedClient({buttons[i].left,cy})==static_cast<int>(i) &&
                       HitTestPinnedClient({buttons[i].right-1,cy})==static_cast<int>(i);
        if(count>4)reachable &= HitTestPinnedOverflow({overflow.left,cy}) && !HitTestPinnedOverflow({overflow.right,cy});
      }
      ChromeCheck(HitTestPinnedClient({row.right,cy})==-1 && !HitTestPinnedOverflow({x-1,cy}),
                  "The outside pin margins do not select another client");
    }
  }
  g_pinnedClients.clear();BuildPinnedClientRects();
  std::cout<<"PIN_RESIZE dpi="<<g_uiDpi<<" contained="<<contained<<" collapsed="<<collapsed
           <<" reachable="<<reachable<<" restored="<<restored<<std::endl;
  ChromeCheck(collapsed,"Collapsing the row removes previous pin and overflow hit regions");
  ChromeCheck(restored && reachable,"Re-expanding restores exactly the expected controls and hit regions");
  ChromeCheck(contained,"No overflow hit outside the row or icon wider or taller than its own slot");
}
