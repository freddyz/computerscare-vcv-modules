#pragma once
// Called only on Rack's UI thread. Includes watcher controls only with
// VCVMON_CONTROL. Safe to retry before UI readiness, after scene changes, or
// after toolbar removal.
void installDevWatcherToolbar();
