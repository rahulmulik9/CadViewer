package com.rahul.cadviewer;

import androidx.appcompat.app.AppCompatActivity;

import android.os.Bundle;
import android.widget.TextView;

import com.rahul.cadviewer.databinding.ActivityMainBinding;

public class MainActivity extends AppCompatActivity {

    // Used to load the 'cadviewer' library on application startup.
    static {
        System.loadLibrary("cadviewer");
    }

    private ActivityMainBinding binding;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        binding = ActivityMainBinding.inflate(getLayoutInflater());
        setContentView(binding.getRoot());

        // Show OCCT version + box volume (from native-lib.cpp)
        TextView tv = binding.sampleText;
        tv.setText(stringFromJNI());
    }

    // The 3D area must pause/resume together with the app
    @Override
    protected void onResume() {
        super.onResume();
        binding.occtView.onResume();
    }

    @Override
    protected void onPause() {
        binding.occtView.onPause();
        super.onPause();
    }

    /**
     * A native method that is implemented by the 'cadviewer' native library,
     * which is packaged with this application.
     */
    public native String stringFromJNI();
}