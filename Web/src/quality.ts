export type Quality='auto'|'high'|'balanced';
/** Steps an automatic session moves through: first a softer picture, then no ambient occlusion, bloom or wet reflections, then softer again. */
const LADDER=[{scale:1,effects:true},{scale:.85,effects:true},{scale:.72,effects:true},{scale:.72,effects:false},{scale:.58,effects:false}];
/**
 * Keeps driving smooth by giving up detail in steps, and tries to win it back after a long calm stretch. A step that fails is not tried again,
 * so quality never swings back and forth. Explicit choices always win. Computers aim for 60 frames a second, phones for 30.
 */
export class QualityController {
 level=0;/** Milliseconds spent in slow frames, less the time spent in good ones. Longer gaps are pauses. */private slow=0;
 private calm=0;private best=0;private trial=0;
 constructor(public mode:Quality='auto',public coarse=false){}
 /** Longest frame that still counts as smooth. */
 get budget(){return this.coarse?36:20;}
 /** True when the picture has to be set up again. */
 frame(ms:number){
  if(this.mode!=='auto'||ms>=1000)return false;
  if(ms>this.budget){this.slow+=ms;this.calm=Math.max(0,this.calm-ms*10);}else{this.slow=Math.max(0,this.slow-Math.min(ms,26));this.calm+=ms;}
  this.trial=Math.max(0,this.trial-ms);
  if(this.slow>(this.trial?2500:4000)){this.slow=this.calm=0;if(this.level===LADDER.length-1)return false;if(this.trial)this.best=this.level+1;this.trial=0;this.level++;return true;}
  if(this.calm>30000&&this.level>this.best){this.calm=0;this.level--;this.trial=15000;return true;}
  return false;
 }
 get degraded(){return !LADDER[this.level].effects;}
 /** Phones skip the heavy effects but keep a sharp image until they prove slow. Pixels actually drawn per CSS pixel on a given display: steps always make a difference, whatever the display. */
 ratioFor(device:number){return Math.min(device,this.mode==='balanced'?1:this.mode==='high'||!this.coarse?1.7:1.5)*LADDER[this.level].scale;}
 get detailed(){return this.mode==='high'||this.mode==='auto'&&!this.coarse&&!this.degraded;}
}
