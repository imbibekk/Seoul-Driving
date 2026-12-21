/** Lane arrows in local metres: s along travel (0 tail, 5 tip), t to the driver's left. Convex parts only. */
type Shape=number[][][];
const STEM=(s0:number,s1:number):number[][]=>[[s0,-.13],[s1,-.13],[s1,.13],[s0,.13]];
export const STRAIGHT_ARROW:Shape=[STEM(0,3.4),[[3.4,-.48],[5,0],[3.4,.48]]];
export const LEFT_ARROW:Shape=[STEM(0,3.1),[[2.84,-.13],[3.1,-.13],[3.1,.95],[2.84,.95]],[[2.5,.95],[3.44,.95],[2.97,1.75]]];
export const STRAIGHT_RIGHT_ARROW:Shape=[...STRAIGHT_ARROW,[[1.7,-.13],[1.7,-.9],[1.96,-.9],[1.96,-.13]],[[1.36,-.9],[2.3,-.9],[1.83,-1.7]]];
