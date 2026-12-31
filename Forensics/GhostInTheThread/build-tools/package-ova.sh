#!/usr/bin/env bash
set -euo pipefail
raw_disk=${1:?Usage: package-ova.sh disk.raw output-directory}
out_dir=${2:?Usage: package-ova.sh disk.raw output-directory}
mkdir -p "$out_dir"
out_dir=$(cd -- "$out_dir" && pwd)
vm_name=GhostInTheThread
qemu-img convert -f raw -O vmdk -o subformat=streamOptimized,adapter_type=ide \
    "$raw_disk" "$out_dir/$vm_name-disk1.vmdk"
disk_bytes=$(stat -c %s "$out_dir/$vm_name-disk1.vmdk")
capacity=$(qemu-img info -f raw --output=json "$raw_disk" | python3 -c 'import json,sys; print(json.load(sys.stdin)["virtual-size"])')
cat > "$out_dir/$vm_name.ovf" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<Envelope xmlns="http://schemas.dmtf.org/ovf/envelope/1"
 xmlns:ovf="http://schemas.dmtf.org/ovf/envelope/1"
 xmlns:rasd="http://schemas.dmtf.org/wbem/wscim/1/cim-schema/2/CIM_ResourceAllocationSettingData"
 xmlns:vssd="http://schemas.dmtf.org/wbem/wscim/1/cim-schema/2/CIM_VirtualSystemSettingData">
 <References>
  <File ovf:id="file1" ovf:href="$vm_name-disk1.vmdk" ovf:size="$disk_bytes"/>
 </References>
 <DiskSection>
  <Info>Virtual disk</Info>
  <Disk ovf:diskId="disk1" ovf:fileRef="file1" ovf:capacity="$capacity" ovf:capacityAllocationUnits="byte"
   ovf:format="http://www.vmware.com/interfaces/specifications/vmdk.html#streamOptimized"/>
 </DiskSection>
 <NetworkSection>
  <Info>Appliance network</Info>
  <Network ovf:name="NAT"><Description>Map to NAT with a localhost HTTP forward, or host-only networking.</Description></Network>
 </NetworkSection>
 <VirtualSystem ovf:id="$vm_name">
  <Info>SunshineCTF forensic appliance</Info>
  <Name>$vm_name</Name>
  <OperatingSystemSection ovf:id="101"><Info>Guest operating system</Info><Description>Other Linux (64-bit)</Description></OperatingSystemSection>
  <VirtualHardwareSection>
   <Info>One CPU, 512 MiB RAM, BIOS and IDE disk</Info>
   <System><vssd:ElementName>Virtual Hardware Family</vssd:ElementName><vssd:InstanceID>0</vssd:InstanceID><vssd:VirtualSystemIdentifier>$vm_name</vssd:VirtualSystemIdentifier><vssd:VirtualSystemType>vmx-13</vssd:VirtualSystemType></System>
   <Item><rasd:Caption>1 virtual CPU</rasd:Caption><rasd:Description>Number of Virtual CPUs</rasd:Description><rasd:ElementName>1 virtual CPU</rasd:ElementName><rasd:InstanceID>1</rasd:InstanceID><rasd:ResourceType>3</rasd:ResourceType><rasd:VirtualQuantity>1</rasd:VirtualQuantity></Item>
   <Item><rasd:AllocationUnits>MegaBytes</rasd:AllocationUnits><rasd:Caption>512 MB of memory</rasd:Caption><rasd:Description>Memory Size</rasd:Description><rasd:ElementName>512 MB of memory</rasd:ElementName><rasd:InstanceID>2</rasd:InstanceID><rasd:ResourceType>4</rasd:ResourceType><rasd:VirtualQuantity>512</rasd:VirtualQuantity></Item>
   <Item><rasd:Address>0</rasd:Address><rasd:Caption>IDE Controller</rasd:Caption><rasd:ElementName>IDE Controller</rasd:ElementName><rasd:InstanceID>3</rasd:InstanceID><rasd:ResourceType>5</rasd:ResourceType></Item>
   <Item><rasd:AddressOnParent>0</rasd:AddressOnParent><rasd:Caption>Disk 1</rasd:Caption><rasd:ElementName>Disk 1</rasd:ElementName><rasd:HostResource>ovf:/disk/disk1</rasd:HostResource><rasd:InstanceID>4</rasd:InstanceID><rasd:Parent>3</rasd:Parent><rasd:ResourceType>17</rasd:ResourceType></Item>
   <Item><rasd:AutomaticAllocation>true</rasd:AutomaticAllocation><rasd:Caption>Ethernet adapter</rasd:Caption><rasd:Connection>NAT</rasd:Connection><rasd:ElementName>Ethernet adapter</rasd:ElementName><rasd:InstanceID>5</rasd:InstanceID><rasd:ResourceSubType>E1000</rasd:ResourceSubType><rasd:ResourceType>10</rasd:ResourceType></Item>
  </VirtualHardwareSection>
 </VirtualSystem>
</Envelope>
EOF
(
    cd -- "$out_dir"
    # The OVF manifest is optional. VMware Workstation has rejected otherwise
    # correct hand-built manifests as VMDK digest mismatches, so the portable
    # OVA omits it and publishes an outer SHA-256 checksum instead.
    rm -f -- "$vm_name.mf"
    tar --format=ustar -cf "$vm_name.ova" "$vm_name.ovf" "$vm_name-disk1.vmdk"
    sha256sum "$vm_name.ova" "$vm_name.qcow2" > SHA256SUMS
)
