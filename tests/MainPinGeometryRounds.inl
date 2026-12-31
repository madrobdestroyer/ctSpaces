// Cross-check the rectangles used by the painter and the pointer handlers.
// Only geometry is passed to production code. No cursor or input APIs.
static void TestPinGeometry(unsigned n) {
  constexpr UINT dpis[]={96,96,108,120,132,144,168,192,216,240,288};
  constexpr int widths[]={612,402,519,527,538,556,608,657,704,718,812};
  g_uiDpi=dpis[n];
  const auto scale=[](int v){return ScaleByDpi(v,g_uiDpi);};
  const LONG x=scale(7+n),y=scale(28+n);
  g_rcPinnedArea={x,y,x+scale(widths[n]),y+scale(39)};
  const auto row=GetPinnedClientRowRect();
  ChromeCheck(row.left==x && row.right==g_rcPinnedArea.right && row.top==y+scale(15) &&
              row.bottom>row.top,"The scaled pin strip leaves room for the complete caption");
  const auto hitY=(row.top+row.bottom)/2;
  for(unsigned count:{1u+n%4,5u+n,4u,0u,6u,2u}) {
    g_pinnedClients.clear();
    for(unsigned slot=0;slot<count;++slot)g_pinnedClients.push_back(L"Pin \U0001f4bb "+std::to_wstring(slot));
    BuildPinnedClientRects();
    const auto slots=g_pinnedClientRects;
    const auto more=g_rcPinnedOverflow;
    ChromeCheck(slots.size()==(std::min)(count,4u),"Only the four visible pin slots have a client hit target");
    LONG previous=row.left;
    for(size_t slot=0;slot<slots.size();++slot) {
      const RECT r=slots[slot];
      const int index=static_cast<int>(slot);
      ChromeCheck(r.left==previous && r.right>r.left && r.right<=row.right && r.top==row.top && r.bottom==row.bottom,
                  "Scaled pin regions remain adjacent, nonempty and inside the row");
      ChromeCheck(HitTestPinnedClient({r.left,r.top})==index && HitTestPinnedClient({r.right-1,r.bottom-1})==index &&
                  HitTestPinnedClient({r.right,hitY})!=index && !HitTestPinnedOverflow({r.right-1,hitY}),
                  "Both included corners and the exclusive right edge select only their own pin");
      previous=r.right;
    }
    if(count>4) {
      ChromeCheck(more.left>=previous && more.right<=row.right && more.right>more.left &&
                  HitTestPinnedOverflow({more.left,hitY}) && HitTestPinnedOverflow({more.right-1,hitY}) &&
                  !HitTestPinnedOverflow({more.right,hitY}) && HitTestPinnedClient({more.left,hitY})<0,
                  "Overflow is distinct from the last visible client even at fractional scaling");
      ChromeCheck(HitTestPinnedClient({more.left-1,hitY})<0 && !HitTestPinnedOverflow({more.left-1,hitY}),
                  "The gap does not act on a client");
    } else {
      ChromeCheck(IsRectEmpty(&more) && !HitTestPinnedOverflow({previous+scale(7),hitY}),
                  "Reducing the number of pinned clients removes the old overflow hit target");
    }
    ChromeCheck(HitTestPinnedClient({x,row.top-1})<0 && HitTestPinnedClient({x,row.bottom})<0 &&
                HitTestPinnedClient({x-1,hitY})<0 && HitTestPinnedClient({row.right,hitY})<0,
                "Blank space, labels and neighboring rows cannot activate a pin");
  }
  g_pinnedClients.clear();
  BuildPinnedClientRects();
  std::cout<<"PIN_GEOMETRY dpi="<<g_uiDpi<<" width="<<widths[n]<<std::endl;
}
