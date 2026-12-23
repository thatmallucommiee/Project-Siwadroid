package com.siwadroid;

import android.app.Activity;
import android.os.Bundle;
import android.graphics.Typeface;
import android.view.Gravity;
import android.widget.LinearLayout;
import android.widget.TextView;

public final class MainActivity extends Activity {
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER_VERTICAL);
        root.setPadding(pad, pad, pad, pad);
        root.setBackgroundColor(0xFF101114);

        TextView title = new TextView(this);
        title.setText("SIWADROID");
        title.setTextColor(0xFFFFFFFF);
        title.setTextSize(28);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);

        TextView status = new TextView(this);
        status.setText("Android application scaffold\\n\\nRuntime status: not integrated\\nGraphics diagnostics: pending\\nCompatibility status: experimental");
        status.setTextColor(0xFFB8BBC4);
        status.setTextSize(15);
        status.setLineSpacing(8, 1.0f);

        root.addView(title);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        );
        params.topMargin = pad / 2;
        root.addView(status, params);
        setContentView(root);
    }
}