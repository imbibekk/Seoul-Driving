export type Quality='auto'|'high'|'balanced';
/** One-way adaptation avoids oscillating quality while driving. Explicit choices always win. */
export class QualityController {
 degraded=false;private slow=0;
 constructor(public mode:Quality='auto',public coarse=false){}
 frame(ms:number){if(this.mode!=='auto'||this.degraded)return false;if(ms>24&&ms<200)this.slow++;else this.slow=Math.max(0,this.slow-1);if(this.slow>180){this.degraded=true;return true;}return false;}
 get detailed(){return this.mode==='high'||this.mode==='auto'&&!this.coarse&&!this.degraded;}
}
