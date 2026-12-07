package com.rahul.cadviewer;

import androidx.activity.result.ActivityResultLauncher;
import androidx.activity.result.contract.ActivityResultContracts;
import androidx.appcompat.app.AppCompatActivity;

import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.View;
import android.widget.Toast;

import com.rahul.cadviewer.databinding.ActivityMainBinding;

public class MainActivity extends AppCompatActivity {

    // Used to load the 'cadviewer' library on application startup.
    static {
        System.loadLibrary("cadviewer");
    }

    private ActivityMainBinding binding;

    // Android's file picker. Returns the picked file as a content:// Uri.
    private final ActivityResultLauncher<String[]> openFileLauncher =
            registerForActivityResult(new ActivityResultContracts.OpenDocument(), this::onFilePicked);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        binding = ActivityMainBinding.inflate(getLayoutInflater());
        setContentView(binding.getRoot());

        // Show OCCT version + box volume (from native-lib.cpp)
        binding.sampleText.setText(stringFromJNI());

        // "Open" button -> file picker. "*/*" because phones do not agree on a
        // type for STEP files; we check the extension ourselves.
        binding.openButton.setOnClickListener(v -> openFileLauncher.launch(new String[]{"*/*"}));
    }

    private void onFilePicked(Uri uri) {
        if (uri == null) {
            return;   // user pressed Back in the picker
        }
        String name = getFileName(uri);
        String lower = name.toLowerCase();
        if (!lower.endsWith(".step") && !lower.endsWith(".stp")) {
            Toast.makeText(this, "Please pick a STEP file (.step / .stp)", Toast.LENGTH_LONG).show();
            return;
        }

        setLoading(true, name);
        binding.occtView.loadModel(uri, name, error -> {
            setLoading(false, name);
            if (error.isEmpty()) {
                binding.sampleText.setText(name);
            } else {
                Toast.makeText(this, error, Toast.LENGTH_LONG).show();
            }
        });
    }

    /** Spinner + disabled button while a file is loading. */
    private void setLoading(boolean loading, String name) {
        binding.loadingSpinner.setVisibility(loading ? View.VISIBLE : View.GONE);
        binding.openButton.setEnabled(!loading);
        if (loading) {
            binding.sampleText.setText("Loading " + name + " ...");
        }
    }

    /** The file name as shown in the picker, e.g. "bracket.step". */
    private String getFileName(Uri uri) {
        String name = "model";
        try (Cursor cursor = getContentResolver().query(
                uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                String value = cursor.getString(0);
                if (value != null) {
                    name = value;
                }
            }
        }
        return name;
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