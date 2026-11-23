#pragma once
// Managed builds accept only the explicitly owned custom-data allocation.
// Standalone builds keep their upstream partition policy.
bool launcher_store_valid();
