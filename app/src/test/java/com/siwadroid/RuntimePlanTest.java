package com.siwadroid;

import org.junit.Test;
import static org.junit.Assert.assertEquals;

public class RuntimePlanTest {
    @Test public void selectsFirstSupportedAbiInAndroidOrder() {
        assertEquals(RuntimePlan.HostAbi.ARM64,
                RuntimePlan.classifyAbi(new String[]{"arm64-v8a", "armeabi-v7a"}));
        assertEquals(RuntimePlan.HostAbi.X86_64,
                RuntimePlan.classifyAbi(new String[]{"x86_64", "arm64-v8a"}));
        assertEquals(RuntimePlan.HostAbi.ARM32,
                RuntimePlan.classifyAbi(new String[]{"armeabi-v7a"}));
    }

    @Test public void unsupportedOrMissingAbiIsExplicit() {
        assertEquals(RuntimePlan.HostAbi.UNSUPPORTED, RuntimePlan.classifyAbi(null));
        assertEquals(RuntimePlan.HostAbi.UNSUPPORTED,
                RuntimePlan.classifyAbi(new String[]{"mips"}));
    }

    @Test public void workingSetBudgetIsBoundedByFreeAndTotalMemory() {
        long gb = 1024L * 1024L * 1024L;
        assertEquals(1536, RuntimePlan.computeWorkingSetBudgetMb(8 * gb, 3 * gb));
        assertEquals(716, RuntimePlan.computeWorkingSetBudgetMb(2 * gb, 4 * gb));
        assertEquals(0, RuntimePlan.computeWorkingSetBudgetMb(0, 4 * gb));
        assertEquals(0, RuntimePlan.computeWorkingSetBudgetMb(4 * gb, -1));
    }
}
