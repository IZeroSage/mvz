#pragma once

#if !UE_BUILD_SHIPPING
class AAshGame;

/** Single-process game smoke test. Invoke only from game mode ticks in -MVZVerify. */
void VerifyVigil(AAshGame* Game, float DeltaTime);
#endif
