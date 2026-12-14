// Who the save door (Bof3xSaveDoor) answers, in a release build: RecompLauncher
// alone. The debug build type's own copy of this class
// (src/debug/java/org/bof3x/app/Bof3xDoorCallers.java) may add one test caller;
// this one never does, so no release APK holds a second pair
// (docs/android-save-door.md, "Our door, as built").
package org.bof3x.app;

final class Bof3xDoorCallers {
    private Bof3xDoorCallers() {}

    /**
     * {package name, SHA-256 of its one signing certificate, lower-case hex}.
     * RecompLauncher's release key: measured from its 0.95.0-beta.2 APK with
     * apksigner (docs/android-save-door.md section 4).
     */
    static final String[][] PAIRS = {
        {"com.recomplauncher.app", "d8da33070e8d7a714ec7fc5af25bec00656410276c8b9b9d7d13e7996cace3c5"},
    };
}
