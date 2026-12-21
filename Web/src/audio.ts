/** Original synthesized engine tone. Audio starts only after an explicit user gesture. */
export class EngineAudio {
 context?:AudioContext;gain?:GainNode;oscillators:OscillatorNode[]=[];enabled=false;
 async toggle(){
  if(!this.context){this.context=new AudioContext();this.gain=this.context.createGain();this.gain.gain.value=0;const filter=this.context.createBiquadFilter();filter.type='lowpass';filter.frequency.value=350;filter.connect(this.gain);this.gain.connect(this.context.destination);for(const mult of [1,2.01]){const osc=this.context.createOscillator();osc.type='sawtooth';osc.frequency.value=40*mult;osc.connect(filter);osc.start();this.oscillators.push(osc);}}
  await this.context.resume();this.enabled=!this.enabled;return this.enabled;
 }
 update(speed:number,driving:boolean){if(!this.context||!this.gain)return;const now=this.context.currentTime;this.gain.gain.setTargetAtTime(this.enabled&&driving?.018:0,now,.1);this.oscillators.forEach((o,i)=>o.frequency.setTargetAtTime((38+Math.abs(speed)*2.7)*(i?2.01:1),now,.08));}
}
