package com.celerybeef.detection;

import androidx.appcompat.app.AppCompatActivity;

import android.graphics.Color;
import android.os.Bundle;
import android.util.Log;
import android.widget.TextView;

import com.celerybeef.detection.databinding.ActivityMainBinding;

public class MainActivity extends AppCompatActivity {

    // Used to load the 'detection' library on application startup.
    static {
        System.loadLibrary("detection");
    }

    private ActivityMainBinding binding;
    private TextView search;
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        binding = ActivityMainBinding.inflate(getLayoutInflater());
        setContentView(binding.getRoot());

        // Example of a call to a native method
        TextView tv = binding.sampleText;
        tv.setText("用内核，gg修改器读这个下面这个地址，搜索:9999");
        tv = binding.sampleText1;
        tv.setText("0x" + Long.toHexString(getAddress()));
        search = binding.sampleText2;

        new Thread(new Runnable() {
            @Override
            public void run() {
                while(true){
                    if(search()){
                        search.post(new Runnable() {
                            @Override
                            public void run() {
                                search.setText("被读了");
                                search.setTextColor(Color.RED);
                            }
                        });
                    }
                    try {
                        Thread.sleep(500);
                    } catch (InterruptedException e) {
                        throw new RuntimeException(e);
                    }
                }
            }
        }).start();
    }

    /**
     * A native method that is implemented by the 'detection' native library,
     * which is packaged with this application.
     */
    public native long getAddress();
    public native boolean search();
}