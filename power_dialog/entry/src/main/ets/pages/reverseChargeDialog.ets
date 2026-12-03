/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

import common from '@ohos.app.ability.common';
import ConfigurationConstant from '@ohos.app.ability.ConfigurationConstant';
import UIExtensionContentSession from '@ohos.app.ability.UIExtensionContentSession';

const TAG: string = 'ReverseChargeDialog';

/** Layout constants. */
const DIALOG_PADDING: number = 24;
const OPTION_PADDING: number = 16;
const OPTION_RADIUS: number = 16;
const OPTION_SPACE: number = 8;
const OPTION_TOP_MARGIN: number = 16;
const CONFIRM_TOP_MARGIN: number = 24;
const CONFIRM_HEIGHT: number = 40;
const CONFIRM_RADIUS: number = 20;
const INDICATOR_SIZE: number = 20;
const INDICATOR_DOT_SIZE: number = 10;
const INDICATOR_STROKE: number = 1.5;

/** Index of the two selectable connection modes. */
const OPTION_BROWSE_FILES: number = 0;
const OPTION_REVERSE_CHARGE: number = 1;
const NO_PRESSED_OPTION: number = -1;

/**
 * Device connection mode dialog.
 *
 * Layout:
 *   - a centred title at the very top;
 *   - two option rows, identical in style, only the texts differ. Each row is
 *     transparent (i.e. the same colour as the dialog) at rest and turns light
 *     grey while pressed or long pressed. The texts are stacked vertically and
 *     left aligned, with a round radio indicator on the right showing which row
 *     is currently selected;
 *   - a centred rounded rectangle confirm button at the bottom.
 */
@CustomDialog
struct ReverseChargeCustomDialog {
  controller?: CustomDialogController;
  onConfirm: (index: number) => void = () => {
  };
  /** Reverse charge is already in effect when this dialog pops up, so it is preselected. */
  @State selectedIndex: number = OPTION_REVERSE_CHARGE;
  @State pressedIndex: number = NO_PRESSED_OPTION;

  @Builder
  buildTitle() {
    Text($r('app.string.select_dev_connection_mode_title'))
      .fontSize($r('sys.float.Title_S'))
      .fontColor($r('sys.color.font_primary'))
      .fontWeight(FontWeight.Bold)
      .textAlign(TextAlign.Center)
      .width('100%')
  }

  @Builder
  buildIndicator(index: number) {
    Stack() {
      Circle()
        .width(INDICATOR_SIZE)
        .height(INDICATOR_SIZE)
        .fill(Color.Transparent)
        .stroke(this.selectedIndex === index ?
          $r('sys.color.font_emphasize') : $r('sys.color.font_tertiary'))
        .strokeWidth(INDICATOR_STROKE)
      if (this.selectedIndex === index) {
        Circle()
          .width(INDICATOR_DOT_SIZE)
          .height(INDICATOR_DOT_SIZE)
          .fill($r('sys.color.font_emphasize'))
      }
    }
    .width(INDICATOR_SIZE)
    .height(INDICATOR_SIZE)
    .margin({ left: '12vp' })
  }

  @Builder
  buildOption(title: Resource, description: Resource, index: number) {
    Row() {
      Column() {
        Text(title)
          .fontSize($r('sys.float.Body_L'))
          .fontColor($r('sys.color.font_primary'))
          .fontWeight(FontWeight.Medium)
          .textAlign(TextAlign.Start)
          .width('100%')
        Text(description)
          .fontSize($r('sys.float.Body_S'))
          .fontColor($r('sys.color.font_secondary'))
          .fontWeight(FontWeight.Regular)
          .textAlign(TextAlign.Start)
          .width('100%')
          .margin({ top: '4vp' })
      }
      .alignItems(HorizontalAlign.Start)
      .layoutWeight(1)

      this.buildIndicator(index)
    }
    .width('100%')
    .alignItems(VerticalAlign.Center)
    .padding(OPTION_PADDING)
    .borderRadius(OPTION_RADIUS)
    .backgroundColor(this.pressedIndex === index ?
      $r('sys.color.interactive_pressed') : Color.Transparent)
    .onTouch((event: TouchEvent) => {
      if (event.type === TouchType.Down) {
        this.pressedIndex = index;
      } else if (event.type === TouchType.Up || event.type === TouchType.Cancel) {
        this.pressedIndex = NO_PRESSED_OPTION;
      }
    })
    .onClick(() => {
      this.selectedIndex = index;
    })
  }

  @Builder
  buildConfirmButton() {
    Button($r('app.string.confirm_button'))
      .width('100%')
      .height(CONFIRM_HEIGHT)
      .borderRadius(CONFIRM_RADIUS)
      .backgroundColor($r('sys.color.comp_background_emphasize'))
      .fontColor($r('sys.color.font_on_primary'))
      .fontSize($r('sys.float.Body_L'))
      .fontWeight(FontWeight.Medium)
      .onClick(() => {
        this.onConfirm(this.selectedIndex);
      })
  }

  build() {
    Column() {
      this.buildTitle();

      Column({ space: OPTION_SPACE }) {
        this.buildOption($r('app.string.browse_files_option'),
          $r('app.string.browse_files_option_description'), OPTION_BROWSE_FILES);
        this.buildOption($r('app.string.reverse_charge_option'),
          $r('app.string.reverse_charge_option_description'), OPTION_REVERSE_CHARGE);
      }
      .width('100%')
      .margin({ top: OPTION_TOP_MARGIN });

      Column() {
        this.buildConfirmButton();
      }
      .width('100%')
      .margin({ top: CONFIRM_TOP_MARGIN });
    }
    .width('100%')
    .padding(DIALOG_PADDING)
    .borderRadius($r('sys.float.ohos_id_corner_radius_dialog'))
    .backgroundColor($r('sys.color.comp_background_primary'))
  }
}

@Entry
@Component
struct ReverseChargeDialog {
  private mContext: common.UIExtensionContext | undefined = undefined;
  @StorageProp('currentColorMode') @Watch('onColorModeChange')
  currentMode: number = AppStorage.get('currentColorMode') as number;
  @State outBorderColor: ResourceColor = 'rgba(0, 0, 0, 0.1)';

  dialogController: CustomDialogController = new CustomDialogController({
    builder: ReverseChargeCustomDialog({
      onConfirm: (index: number) => {
        this.onConfirm(index);
      }
    }),
    cancel: this.existApp,
    autoCancel: false,
    alignment: DialogAlignment.Center,
    customStyle: false,
    shadow: ShadowStyle.OUTER_FLOATING_MD,
    borderWidth: '1vp',
    borderColor: this.outBorderColor,
    cornerRadius: $r('sys.float.ohos_id_corner_radius_dialog'),
    backgroundColor: Color.Transparent,
    width: '400vp'
  });

  aboutToAppear(): void {
    console.info(TAG, `aboutToAppear currentMode:${this.currentMode}`);
    let storage = LocalStorage.getShared();
    this.mContext = storage.get<common.UIExtensionContext>('context');
    this.onColorModeChange();
  }

  aboutToDisappear(): void {
    console.info(TAG, 'aboutToDisappear');
  }

  onConfirm(index: number): void {
    console.info(TAG, `device connection mode confirmed, selected index: ${index}`);
    // The selected mode is only logged for now. To persist it, write the battery
    // config here, e.g. set "reverse_super_charge" to "0"/"1"/"2".
    this.terminateDialog();
  }

  existApp(): void {
    console.info(TAG, 'device connection mode dialog back key pressed');
    this.terminateDialog();
  }

  private terminateDialog(): void {
    try {
      if (this.dialogController) {
        this.dialogController.close();
      }
    } catch (err) {
      console.error(TAG, `close dialog failed: ${JSON.stringify(err)}`);
    }
    try {
      let storage = LocalStorage.getShared();
      let session = storage.get<UIExtensionContentSession>('session');
      if (session) {
        console.info(TAG, 'terminateSelf');
        session.terminateSelf();
      }
    } catch (err) {
      console.error(TAG, `terminateSelf failed: ${JSON.stringify(err)}`);
    }
  }

  onColorModeChange(): void {
    if (this.currentMode === ConfigurationConstant.ColorMode.COLOR_MODE_DARK) {
      this.outBorderColor = 'rgba(0, 0, 0, 0.4)';
    } else {
      this.outBorderColor = 'rgba(0, 0, 0, 0.1)';
    }
  }

  build() {
    Column(this.dialogController.open()) {
    }
  }
}
