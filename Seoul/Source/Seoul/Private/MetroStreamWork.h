#pragma once
#include <coroutine>
#include <exception>
// All geometry still runs on the game thread. Suspend at record boundaries
// before any component is registered. Cancellation just destroys local buffers.
// Never expose a partial tile to physics, GPS, traffic or the renderer.
struct FStreetWork {
 struct promise_type;
 using Handle=std::coroutine_handle<promise_type>;
 struct promise_type {
  bool ok=false;
  FStreetWork get_return_object(){return FStreetWork(Handle::from_promise(*this));}
  std::suspend_always initial_suspend()noexcept{return {};}
  std::suspend_always final_suspend()noexcept{return {};}
  void return_value(bool success)noexcept{ok=success;}
  void unhandled_exception(){std::terminate();}
 };
 Handle handle;
 explicit FStreetWork(Handle h=nullptr):handle(h){}
 FStreetWork(const FStreetWork&)=delete;
 FStreetWork& operator=(const FStreetWork&)=delete;
 FStreetWork& operator=(FStreetWork&& next)noexcept{
  if(this!=&next){cancel();handle=next.handle;next.handle=nullptr;}
  return *this;
 }
 ~FStreetWork(){cancel();}
 void cancel(){if(handle){handle.destroy();handle=nullptr;}}
 // A paused build is valid, but not yet resident. The caller checks tiles.
 bool advance(){
  handle.resume();
  if(!handle.done())return true;
  bool ok=handle.promise().ok;
  cancel();return ok;
 }
};
