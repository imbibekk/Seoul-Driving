// Optional system speech. Only original dispatch lines go to the local Korean system voice.
#include "CoreMinimal.h"
#if PLATFORM_MAC
#import <AVFoundation/AVFoundation.h>
void CurbVoice(const char* line){
 NSString* text=line?[NSString stringWithUTF8String:line]:nil;
 dispatch_async(dispatch_get_main_queue(), ^{
  static AVSpeechSynthesizer* speaker=nil;
  if(!speaker)speaker=[[AVSpeechSynthesizer alloc] init];
  [speaker stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
  if(text.length){
   AVSpeechSynthesisVoice* voice=[AVSpeechSynthesisVoice voiceWithLanguage:@"ko-KR"];
   if(!voice)return;
   AVSpeechUtterance* caption=[AVSpeechUtterance speechUtteranceWithString:text];
   caption.voice=voice;caption.rate=.48f;caption.volume=.58f;
   [speaker speakUtterance:caption];
  }
 });
}
#endif
