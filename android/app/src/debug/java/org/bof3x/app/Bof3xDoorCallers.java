// Who the save door (Bof3xSaveDoor) answers, in a debug build: RecompLauncher,
// and, when the build was given one, one test caller (the Gradle property
// bof3x.doorTestCaller=<package>:<sha-256>, android/app/build.gradle; the test
// caller is android/doorcaller). A debug build made without the property
// answers RecompLauncher alone. The release build type has its own copy of
// this class (src/release/java), which holds RecompLauncher's pair only.
package org.bof3x.app;

import org.bof3x.tmp.BuildConfig;

final class Bof3xDoorCallers {
    private Bof3xDoorCallers() {}

    private static final String[] RECOMPLAUNCHER =
        {"com.recomplauncher.app", "d8da33070e8d7a714ec7fc5af25bec00656410276c8b9b9d7d13e7996cace3c5"};

    /** {package name, SHA-256 of its one signing certificate, lower-case hex}. */
    static final String[][] PAIRS = BuildConfig.DOOR_TEST_CALLER.isEmpty()
        ? new String[][] {RECOMPLAUNCHER}
        : new String[][] {RECOMPLAUNCHER, BuildConfig.DOOR_TEST_CALLER.split(":", 2)};
}
