// Checked changes to the coordinates of pre-existing surface road vertices.
// Byte comparisons happen when each matching buffer is decompressed.
struct PointEdit{char name[32];int offset;uint32_t from,to;};
static bool readAlignment(const uint8_t* bytes,size_t size,std::vector<PointEdit>& output,bool surveyed=false){
 if(!bytes||size<12||!output.empty())return false;
 size_t pos=0;
 auto integer=[&](){int value;std::memcpy(&value,bytes+pos,4);pos+=4;return value;};
 int magic=integer(),buffers=integer(),entries=integer();
 // ALG2 is reserved for the independently measured library approach.
 // Keep the sub-eight-metre guard on every ordinary survey, and bound
 // the extra buffer to a single surface tile and four centreline nodes.
 if(surveyed&&(buffers!=2||entries>48))return false;
 if(magic!=(surveyed?0x32474c41:0x31474c41)||buffers<2||buffers>800||entries<buffers||entries>50000||
    size!=12+36u*buffers+12u*entries)return false;
 std::vector<PointEdit> edits;
 bool lanesFound=false;
 for(int i=0;i<buffers;i++){
  if(size-pos<36)return false;
  PointEdit row{};
  std::memcpy(row.name,bytes+pos,32);pos+=32;
  if(row.name[31]!=0||(i&&std::strcmp(edits.back().name,row.name)>=0))return false;
  size_t len=std::strlen(row.name);
  if(len<7||std::strcmp(row.name+len-4,".bin")!=0)return false;
  bool laneFile=std::strcmp(row.name,"lanes.bin")==0;lanesFound|=laneFile;
  if(surveyed&&(laneFile?i!=1:std::strcmp(row.name,"-13_6.bin")!=0))return false;
  if(!laneFile)for(size_t j=0;j<len-4;j++){
   char c=row.name[j];if(c!='-'&&c!='_'&&(c<'0'||c>'9'))return false;
  }
  int count=integer(),previous=-4;
  if(count<1||count>entries||size-pos<count*12u)return false;
  if(surveyed&&(laneFile?count!=12:(count<8||count%2)))return false;
  for(int j=0;j<count;j++){
   row.offset=integer();row.from=uint32_t(integer());row.to=uint32_t(integer());
   if(row.offset<=previous||row.offset%4||row.offset>31999996||row.from==row.to||
      (laneFile?(row.offset<16||(row.offset-16)%20>8):row.offset<50816))return false;
   float before,after;
   std::memcpy(&before,&row.from,4);std::memcpy(&after,&row.to,4);
   if(!(std::abs(before-after)<=(surveyed?14.5f:8.0f)&&std::abs(after)<40000.f))return false;
   if(surveyed){
    bool east=before>-12700.f&&before< -12500.f&&after>-12700.f&&after< -12500.f;
    bool south=before>6500.f&&before<6800.f&&after>6500.f&&after<6800.f;
    bool height=laneFile&&(row.offset-16)%20==8&&std::abs(before-after)<.55f&&std::abs(after)<30.f;
    if(!east&&!south&&!height)return false;
    if(laneFile&&((east&&(row.offset-16)%20!=0)||(south&&(row.offset-16)%20!=4)))return false;
   }
   previous=row.offset;edits.push_back(row);
  }
 }
 if(int(edits.size())!=entries||pos!=size||!lanesFound)return false;
 output.swap(edits);return true;
}
