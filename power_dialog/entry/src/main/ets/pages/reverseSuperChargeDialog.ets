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

import batteryInfo from '@ohos.batteryInfo';
import UIExtensionContentSession from '@ohos.app.ability.UIExtensionContentSession';

const TAG: string = 'rSCDialog';
const DEFAULT_SELECTED_INDEX: number = 1;
enum ConnectionMode {
  BROWSE_FILE = '1',
  REVERSE_CHARGE = '2'
}

interface SheetInfoEx extends SheetInfo {
  subTitle?: ResourceStr;
  key: string;
}

@CustomDialog
struct ReverseSuperChargeSelectDialog {
  controller?: CustomDialogController;
  title: ResourceStr = '';
  confirmValue: ResourceStr = '';
  @State selectedIndex: number = DEFAULT_SELECTED_INDEX;
  radioContent: SheetInfoEx[] = [];
  onConfirm: () => void = () => {};

  build() {
    Column() {
      Text(this.title)
        .fontWeight(FontWeight.Bold)
        .fontSize($r('sys.float.Title_S'))
        .fontColor($r('sys.color.font_primary'))
        .width('100%')
        .constraintSize({ minHeight: 56 })
        .textAlign(TextAlign.Center)
        .padding({ left: 24, right: 24, top: 15, bottom: 15 })
        .margin({ bottom: 8 })

      Column() {
        ForEach(this.radioContent, (item: SheetInfoEx, index: number) => {
          Row() {
            Column() {
              Text(item.title)
                .fontWeight(FontWeight.Medium)
                .fontSize($r('sys.float.Body_L'))
                .fontColor($r('sys.color.font_primary'))

              Text(item.subTitle)
                .fontWeight(FontWeight.Regular)
                .fontSize($r('sys.float.Body_M'))
                .fontColor($r('sys.color.font_secondary'))
                .margin({ top: 2 })
            }
            .alignItems(HorizontalAlign.Start)
            .layoutWeight(1)
            .margin({ right: 12 })

            Radio({ value: item.key, group: 'rscRadioGroup' })
              .size({ width: 20, height: 20 })
              .checked(this.selectedIndex === index)
              .hitTestBehavior(HitTestMode.None)
          }
          .width('100%')
          .constraintSize({ minHeight: 56 })
          .padding({ left: 8, right: 8, top: 7, bottom: 7 })
          .borderRadius($r('sys.float.corner_radius_level8'))
          .stateStyles({
            normal: {
              .backgroundColor(Color.Transparent)
            },
            pressed: {
              .backgroundColor($r('sys.color.interactive_pressed'))
            }
          })
          .onClick(() => {
            this.selectedIndex = index;
            item.action();
          })
          if (index < this.radioContent.length - 1) {
            Divider()
              .color($r('sys.color.comp_divider'))
              .margin({ left: 8, right: 8 })
          }
        }, (item: SheetInfoEx) => item.key)
      }
      .width('calc(100% - 32vp)')
      .margin({ left: 16, right: 16 })

      Button() {
        Text(this.confirmValue)
          .fontWeight(FontWeight.Medium)
          .fontSize($r('sys.float.Body_L'))
          .fontColor($r('sys.color.font_emphasize'))
          .maxLines(1)
          .textOverflow({ overflow: TextOverflow.Ellipsis })
      }
      .buttonStyle(ButtonStyleMode.NORMAL)
      .padding({ left: 16, right: 16 })
      .margin({ top: 16, left: 16, right: 16 })
      .width('calc(100% - 32vp)')
      .constraintSize({ minHeight: 40 })
      .onClick(() => {
        this.onConfirm();
      })
    }
    .width('calc(100% - 32vp)')
    .constraintSize({ maxWidth: 400 })
    .padding({ bottom: 16 })
    .backgroundColor($r('sys.color.ohos_id_color_dialog_bg'))
    .borderRadius($r('sys.float.ohos_id_corner_radius_dialog'))
  }
}

@Entry
@Component
struct ReverseSuperChargeDialog {
  @State radioContent: SheetInfoEx[] = [];
  private openTimer: number = -1;

  private radioBrowseFile: SheetInfoEx = {
    title: $r('app.string.browse_files_option'),
    subTitle: $r('app.string.browse_files_option_description'),
    key: ConnectionMode.BROWSE_FILE,
    action: () => {
      this.setReverseSuperChargeConfig(ConnectionMode.BROWSE_FILE);
      this.closeDialog();
    }
  };

  private radioSuperCharge: SheetInfoEx = {
    title: $r('app.string.reverse_charge_option'),
    subTitle: $r('app.string.reverse_charge_option_description'),
    key: ConnectionMode.REVERSE_CHARGE,
    action: () => {
      this.setReverseSuperChargeConfig(ConnectionMode.REVERSE_CHARGE);
      this.closeDialog();
    }
  };

  dialogControllerList: CustomDialogController = new CustomDialogController({
    builder: ReverseSuperChargeSelectDialog({
      title: $r('app.string.select_dev_connection_mode_title'),
      confirmValue: $r('app.string.confirm_button'),
      radioContent: this.radioContent,
      onConfirm: () => {
        this.closeDialog();
      },
    }),
    alignment: DialogAlignment.Center,
    customStyle: true,
    autoCancel: true,
    cancel: () => {
      this.closeDialog();
    }
  });

  setReverseSuperChargeConfig(value: string): void {
    try {
      let ret = batteryInfo.setBatteryConfig('reverse_super_charge', value);
      if (ret !== 0) {
        console.error(TAG + ' set reverse_super_charge failed, ret = ' + ret);
      }
    } catch (err) {
      console.error(TAG + ' set reverse_super_charge failed: ' + JSON.stringify(err));
    }
  }

  async closeDialog(): Promise<void> {
    let session = AppStorage.get<UIExtensionContentSession>('session');
    if (!session) {
      console.error(TAG + ' get session failed');
      return;
    }
    try {
      await session.terminateSelf();
      console.info(TAG + ' terminateSelf success');
    } catch (err) {
      console.error(TAG + ' terminateSelf error: ' + JSON.stringify(err));
    }
  }

  aboutToAppear() {
    console.info(TAG + ' aboutToAppear');
    this.radioContent.push(this.radioBrowseFile);
    this.radioContent.push(this.radioSuperCharge);
    this.openTimer = setTimeout(() => {
      this.dialogControllerList.open();
    });
  }

  aboutToDisappear() {
    if (this.openTimer !== -1) {
      clearTimeout(this.openTimer);
      this.openTimer = -1;
    }
  }

  build() {
  }
}
