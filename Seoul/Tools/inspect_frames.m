// Read-only visual smoke checks for camera captures. Standard macOS frameworks.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <math.h>
enum { W=160,H=90,N=W*H };
int main(int argc,const char** argv){
 @autoreleasepool {
  if(argc<2)return 2;
  NSInteger count=NSProcessInfo.processInfo.environment[@"SEOUL_FILM"].integerValue;
  BOOL film=count>0;
  BOOL signs=NSProcessInfo.processInfo.environment[@"SEOUL_SIGNS"].boolValue;
  // Central portion of each billboard in the 78 degree first-person views.
  // Samples are in 160x90 output pixels. Ignore traffic and the screen edges.
  const int windows[2][4]={{66,22,32,23},{83,26,14,18}};
  const char *addresses[2]={"152","148"};
  double rgb[2][3][3]={0};
  BOOL seen[2][3]={0};
  if(film&&((count!=144&&count!=192&&count!=96)||argc!=count+1))return 2;
  size_t fixedWidth=0,fixedHeight=0;
  NSMutableArray<NSData*> *frames=[NSMutableArray array];
  for(int k=1;k<argc;++k){
   @autoreleasepool {
    NSString *path=[NSString stringWithUTF8String:argv[k]];
    NSURL *url=[NSURL fileURLWithPath:path];
    CGImageSourceRef source=CGImageSourceCreateWithURL((__bridge CFURLRef)url,NULL);
    if(!source){fprintf(stderr,"Unreadable capture %s\n",argv[k]);return 3;}
    CGImageRef image=CGImageSourceCreateImageAtIndex(source,0,NULL);
    BOOL complete=CGImageSourceGetStatusAtIndex(source,0)==kCGImageStatusComplete;
    CFRelease(source);
    if(!image||!complete||CGImageGetWidth(image)<W||CGImageGetHeight(image)<H){
     fprintf(stderr,"Incomplete or undersized capture %s\n",argv[k]);return 4;
    }
    if(film||signs){
     size_t w=CGImageGetWidth(image),h=CGImageGetHeight(image);
     if(k==1){fixedWidth=w;fixedHeight=h;}
     if(w!=fixedWidth||h!=fixedHeight||w*9!=h*16){
      fprintf(stderr,"Unexpected film resolution at %s\n",argv[k]);CGImageRelease(image);return 4;
     }
    }
    unsigned char pixels[N*4]={0};
    CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context=CGBitmapContextCreate(pixels,W,H,8,W*4,space,kCGImageAlphaNoneSkipLast|kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    if(!context)return 5;
    CGContextSetInterpolationQuality(context,kCGInterpolationHigh);
    CGContextDrawImage(context,CGRectMake(0,0,W,H),image);
    CGContextRelease(context);CGImageRelease(image);
    if(signs){
     for(int b=0;b<2;b++)for(int cue=0;cue<3;cue++){
      NSString *file=[NSString stringWithFormat:@"%@%@.png",b?@"Track":@"Nine",@[@"First",@"Next",@"Last"][cue]];
      if(![path.lastPathComponent isEqualToString:file])continue;
      const int *v=windows[b];
      seen[b][cue]=YES;
      for(int y=v[1];y<v[1]+v[3];y++)for(int x=v[0];x<v[0]+v[2];x++){
       const unsigned char *px=pixels+(y*W+x)*4;
       for(int ch=0;ch<3;ch++)rgb[b][cue][ch]+=px[ch]/(double)(v[2]*v[3]);
      }
      printf("Light at %s, cue %d, RGB %.1f %.1f %.1f\n",addresses[b],cue+1,rgb[b][cue][0],rgb[b][cue][1],rgb[b][cue][2]);
     }
    }
    unsigned char gray[N];double sum=0.,squares=0.;int highlights=0;
    for(int i=0;i<N;i++){
     unsigned char *p=pixels+i*4;
     gray[i]=(54*p[0]+183*p[1]+19*p[2])>>8;
     if(gray[i]>=244)++highlights;
     sum+=gray[i];squares+=gray[i]*gray[i];
    }
    double mean=sum/N,contrast=sqrt(fmax(0.,squares/N-mean*mean));
    printf("%s  mean %.1f  standard deviation %.1f\n",path.lastPathComponent.UTF8String,mean,contrast);
    if(mean>222.||highlights>N*.45){
     fprintf(stderr,"Overexposed view %s (%.1f%% near white)\n",argv[k],highlights*100./N);return 9;
    }
    if(contrast<3.||mean<1.8){
     fprintf(stderr,"Blank or very low contrast capture %s\n",argv[k]);return 6;
    }
    for(NSUInteger j=(film&&frames.count?frames.count-1:0);j<frames.count;j++){
     const unsigned char *old=frames[j].bytes;
     unsigned long diff=0;
     for(int i=0;i<N;i++)diff+=abs((int)old[i]-(int)gray[i]);
     if(film?diff==0:diff<N*.6){
      fprintf(stderr,"Repeated camera capture %s matches %s\n",argv[k],argv[j+1]);return 7;
     }
    }
    [frames addObject:[NSData dataWithBytes:gray length:N]];
   }
  }
  if(signs)for(int b=0;b<2;b++){
   double *first=rgb[b][0],*next=rgb[b][1],*last=rgb[b][2];
   // Use relative colour changes so exposure and white balance may vary.
   const double cool=(next[1]-next[0])-fmax(first[1]-first[0],last[1]-last[0]);
   const double magenta=(last[2]-last[1])-(first[2]-first[1]);
   if(!seen[b][0]||!seen[b][1]||!seen[b][2]||cool<14.||magenta<4.){
    fprintf(stderr,"Check screen %s. The expected colour changes were missing (%.1f, %.1f). Inspect framing, exposure and material timing.\n",addresses[b],cool,magenta);
    return 8;
   }
   printf("Panel %s passed the three-colour sequence (%.1f, %.1f)\n",addresses[b],cool,magenta);
  }
  printf(film?"Checked %d consecutive film images\n":"Checked %d distinct camera images\n",argc-1);
  return 0;
 }
}
