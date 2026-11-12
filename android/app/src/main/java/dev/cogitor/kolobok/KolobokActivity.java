package dev.cogitor.kolobok;

import android.app.Dialog;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.view.LayoutInflater;
import android.view.View;
import android.view.Window;
import android.widget.Button;
import android.widget.TextView;
import android.window.OnBackInvokedDispatcher;

import androidx.activity.result.ActivityResultLauncher;
import androidx.activity.result.IntentSenderRequest;
import androidx.activity.result.contract.ActivityResultContracts;

import com.google.android.play.core.appupdate.AppUpdateInfo;
import com.google.android.play.core.appupdate.AppUpdateManager;
import com.google.android.play.core.appupdate.AppUpdateManagerFactory;
import com.google.android.play.core.appupdate.AppUpdateOptions;
import com.google.android.play.core.install.InstallStateUpdatedListener;
import com.google.android.play.core.install.model.AppUpdateType;
import com.google.android.play.core.install.model.InstallStatus;
import com.google.android.play.core.install.model.UpdateAvailability;

import org.libsdl.app.SDLActivity;

public class KolobokActivity extends SDLActivity {
    private static final String TAG = "KolobokUpdate";

    private AppUpdateManager updateManager;
    private Dialog updateDialog;
    private boolean updateUiShowing;
    private boolean restartPromptDismissed;
    private final AppUpdateOptions flexibleOptions =
            AppUpdateOptions.newBuilder(AppUpdateType.FLEXIBLE).build();

    private final ActivityResultLauncher<IntentSenderRequest> updateLauncher =
            registerForActivityResult(
                    new ActivityResultContracts.StartIntentSenderForResult(),
                    result -> {
                        if (result.getResultCode() != RESULT_OK) {
                            Log.i(TAG, "update flow finished with code " + result.getResultCode());
                        }
                    });

    private final InstallStateUpdatedListener installListener = state -> {
        if (state.installStatus() == InstallStatus.DOWNLOADED) {
            restartPromptDismissed = false;
            runOnUiThread(this::showRestartDialog);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU && !mBrokenLibraries) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    OnBackInvokedDispatcher.PRIORITY_DEFAULT,
                    () -> {
                        onNativeKeyDown(KeyEvent.KEYCODE_BACK);
                        onNativeKeyUp(KeyEvent.KEYCODE_BACK);
                    }
            );
        }
        updateManager = AppUpdateManagerFactory.create(this);
        updateManager.registerListener(installListener);
        checkForUpdate();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (updateManager == null) {
            return;
        }
        updateManager.getAppUpdateInfo()
                .addOnSuccessListener(info -> {
                    if (info.installStatus() == InstallStatus.DOWNLOADED) {
                        showRestartDialog();
                    }
                });
    }

    @Override
    protected void onDestroy() {
        if (updateManager != null) {
            updateManager.unregisterListener(installListener);
        }
        dismissUpdateDialog();
        super.onDestroy();
    }

    private void checkForUpdate() {
        updateManager.getAppUpdateInfo()
                .addOnSuccessListener(this::onUpdateInfo)
                .addOnFailureListener(e -> Log.w(TAG, "update check failed", e));
    }

    private void onUpdateInfo(AppUpdateInfo info) {
        if (info.installStatus() == InstallStatus.DOWNLOADED) {
            showRestartDialog();
            return;
        }
        if (info.updateAvailability() != UpdateAvailability.UPDATE_AVAILABLE) {
            return;
        }
        if (!info.isUpdateTypeAllowed(flexibleOptions)) {
            return;
        }
        showAvailableDialog(info);
    }

    private void showAvailableDialog(AppUpdateInfo info) {
        if (updateUiShowing || isFinishing()) {
            return;
        }
        showUpdateDialog(
                getString(R.string.update_available_title),
                getString(R.string.update_available_message),
                getString(R.string.update_later),
                getString(R.string.update_now),
                this::dismissUpdateDialog,
                () -> startFlexibleUpdate(info));
    }

    private void showRestartDialog() {
        if (updateUiShowing || restartPromptDismissed || isFinishing()) {
            return;
        }
        showUpdateDialog(
                getString(R.string.update_ready_title),
                getString(R.string.update_ready_message),
                getString(R.string.update_later),
                getString(R.string.update_restart),
                () -> {
                    restartPromptDismissed = true;
                    dismissUpdateDialog();
                },
                () -> updateManager.completeUpdate());
    }

    private void startFlexibleUpdate(AppUpdateInfo info) {
        dismissUpdateDialog();
        try {
            updateManager.startUpdateFlowForResult(info, updateLauncher, flexibleOptions);
        } catch (Exception e) {
            Log.w(TAG, "could not start update flow", e);
        }
    }

    private void showUpdateDialog(
            String title,
            String message,
            String secondaryText,
            String primaryText,
            Runnable onSecondary,
            Runnable onPrimary) {
        dismissUpdateDialog();
        View root = LayoutInflater.from(this).inflate(R.layout.dialog_update, null, false);
        TextView titleView = root.findViewById(R.id.update_title);
        TextView messageView = root.findViewById(R.id.update_message);
        Button secondary = root.findViewById(R.id.update_secondary);
        Button primary = root.findViewById(R.id.update_primary);

        titleView.setText(title);
        messageView.setText(message);
        secondary.setText(secondaryText);
        primary.setText(primaryText);

        Dialog dialog = new Dialog(this);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setContentView(root);
        dialog.setCancelable(true);
        dialog.setOnDismissListener(d -> {
            if (updateDialog == d) {
                updateDialog = null;
                updateUiShowing = false;
            }
        });
        if (dialog.getWindow() != null) {
            dialog.getWindow().setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            int width = (int) (getResources().getDisplayMetrics().widthPixels * 0.72f);
            dialog.getWindow().setLayout(width, android.view.ViewGroup.LayoutParams.WRAP_CONTENT);
        }

        secondary.setOnClickListener(v -> onSecondary.run());
        primary.setOnClickListener(v -> onPrimary.run());

        updateDialog = dialog;
        updateUiShowing = true;
        dialog.show();
    }

    private void dismissUpdateDialog() {
        if (updateDialog != null) {
            updateDialog.dismiss();
            updateDialog = null;
        }
        updateUiShowing = false;
    }

    @Override
    protected String[] getLibraries() {
        return new String[]{
                "SDL3",
                "SDL3_image",
                "SDL3_mixer",
                "main"
        };
    }

    // adb shell am start -n dev.cogitor.kolobok/.KolobokActivity --es args "--debug --quest kasha"
    @Override
    protected String[] getArguments() {
        String args = getIntent().getStringExtra("args");
        return BuildConfig.DEBUG && args != null ? args.trim().split("\\s+") : new String[0];
    }
}
